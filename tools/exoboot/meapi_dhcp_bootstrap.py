"""Offline direct-LAN DHCPv4 bootstrap frame adapter (RFC 2131/2132).

Initial DORA only; no sockets, real DHCP service, relay, renewals,
or radio operations. Trusted serialized supervisor owns upstream input
and address conflict observations. Matching packets are not authenticated.
"""
from dataclasses import dataclass
from ipaddress import IPv4Address
from struct import unpack_from
from meapi_network_model import Mode
from meapi_guest_nic import GuestNICService
from meapi_address_leases import MAX_LEASE

BROADCAST=b"\xff"*6
ZERO=IPv4Address(0)
ALL=IPv4Address(0xffffffff)
TTL=30
MAX_OFFERS=8
DISCOVER,OFFER,REQUEST,ACK,NAK=1,2,3,5,6

def checksum(data):
    if len(data)%2:data+=b"\0"
    n=sum(int.from_bytes(data[i:i+2],"big") for i in range(0,len(data),2))
    while n>>16:n=(n&0xffff)+(n>>16)
    return (~n)&0xffff

def unicast(ip):
    return not (ip.is_unspecified or ip.is_multicast or ip.is_loopback or ip==ALL)

@dataclass(frozen=True)
class Message:
    kind:int
    xid:int
    mac:bytes
    address:IPv4Address
    options:dict

def decode(frame,mac,*,server=False):
    if not isinstance(frame,bytes) or not 282<=len(frame)<=1514:
        raise ValueError("invalid DHCP frame length")
    dst,src=frame[:6],frame[6:12]
    if (frame[12:14]!=b"\x08\x00" or src[0]&1 or src==bytes(6)
        or (server and (dst not in (mac,BROADCAST) or src==mac))
        or (not server and (dst!=BROADCAST or src!=mac))):
        raise ValueError("invalid Ethernet envelope")
    ip=frame[14:]
    if ip[0]!=0x45 or ip[9]!=17 or checksum(ip[:20]):
        raise ValueError("invalid IPv4 envelope")
    total=int.from_bytes(ip[2:4],"big")
    if total<268 or total>len(ip) or int.from_bytes(ip[6:8],"big")&0xbfff:
        raise ValueError("fragment or invalid IPv4 size")
    source,destination=IPv4Address(ip[12:16]),IPv4Address(ip[16:20])
    udp=ip[20:total]
    sport,dport,length,cs=unpack_from("!HHHH",udp)
    if (sport,dport)!=((67,68) if server else (68,67)) or length!=len(udp):
        raise ValueError("invalid DHCP UDP envelope")
    if cs and checksum(ip[12:20]+b"\0\x11"+udp[4:6]+udp):
        raise ValueError("invalid UDP checksum")
    p=udp[8:]
    if (len(p)<241 or p[:4]!=bytes((2 if server else 1,1,6,0))
        or p[28:34]!=mac or p[236:240]!=b"\x63\x82\x53\x63"
        or p[12:16]!=bytes(4) or p[24:28]!=bytes(4)):
        raise ValueError("invalid BOOTP envelope")
    xid=int.from_bytes(p[4:8],"big")
    address=IPv4Address(p[16:20])
    if not xid:raise ValueError("zero transaction id")
    opts={};at=240;ended=False
    while at<len(p):
        code=p[at];at+=1
        if code==0:continue
        if code==255:
            ended=True
            if any(p[at:]):raise ValueError("nonpadding bytes after END")
            break
        if at==len(p):raise ValueError("missing option length")
        n=p[at];at+=1
        if not n or n>len(p)-at or code in opts:
            raise ValueError("invalid or duplicate DHCP option")
        opts[code]=p[at:at+n];at+=n
    if not ended or 52 in opts or len(opts.get(53,b""))!=1:
        raise ValueError("unsupported option encoding")
    for code in (1,50,51,54):
        if code in opts and len(opts[code])!=4:raise ValueError("invalid option size")
    if 3 in opts and len(opts[3])%4:raise ValueError("invalid router list")
    kind=opts[53][0]
    if server:
        if (kind not in (OFFER,ACK,NAK) or not unicast(source)
            or opts.get(54)!=source.packed or destination not in (ALL,address)
            or (kind==NAK and (address!=ZERO or destination!=ALL))
            or (kind!=NAK and not unicast(address))):
            raise ValueError("unsupported DHCP server reply")
    elif (kind not in (DISCOVER,REQUEST) or source!=ZERO or destination!=ALL
          or address!=ZERO or (kind==REQUEST and not all(k in opts for k in (50,54)))):
        raise ValueError("unsupported DHCP client request")
    return Message(kind,xid,mac,address,opts)

class DhcpBootstrap:
    def __init__(self,service):
        if not isinstance(service,GuestNICService):raise ValueError("guest NIC service required")
        self.s=service
        self.pending=None

    def _clear(self):
        if self.pending:
            req=self.pending["request"]
            if self.s.leases.pending.get(req.role) is req:
                del self.s.leases.pending[req.role]
        self.pending=None

    def _check(self,nic,now):
        try:self.s._check(nic,now)
        except ValueError:
            # A foreign handle must not cancel another guest's exchange.
            if self.pending and self.pending["nic"] is not self.s.handle:self._clear()
            raise
        if self.s.f.mode!=Mode.BRIDGE or self.s.f.profile(nic.role).address is not None:
            self._clear();raise ValueError("initial DHCP bridge only")
        if self.pending and (self.pending["nic"] is not nic or now>=self.pending["deadline"]
            or self.s.leases.pending.get(nic.role) is not self.pending["request"]):
            self._clear()
        return bytes.fromhex(nic.mac.replace(":",""))

    def guest_frame(self,nic,frame,now):
        mac=self._check(nic,now)
        m=decode(frame,mac)
        if m.kind==DISCOVER:
            if self.s.status(nic,now)["address"] is not None:
                raise ValueError("renewal not supported")
            if self.pending and self.pending["xid"]==m.xid:
                if self.pending["selected"] is not None:
                    raise ValueError("already requesting")
                return frame
            self._clear()
            self.pending={"nic":nic,"xid":m.xid,"deadline":now+TTL,
                "request":self.s.request_address(nic,now),"offers":{},"selected":None}
            return frame
        q=self.pending
        if not q or q["xid"]!=m.xid:raise ValueError("no matching discovery")
        pair=(m.options[54],m.options[50])
        if pair not in q["offers"] or q["selected"] not in (None,pair):
            raise ValueError("request does not match observed offer")
        q["selected"]=pair
        return frame

    def upstream_frame(self,owner,epoch,nic,frame,now,*,conflict_checked=False):
        self.s.f._check(owner,epoch)
        mac=self._check(nic,now)
        m=decode(frame,mac,server=True)
        q=self.pending
        if not q or m.xid!=q["xid"]:raise ValueError("no matching transaction")
        pair=(m.options[54],m.address.packed)
        if m.kind==OFFER:
            if q["selected"] is not None:raise ValueError("offer after selection")
            self.s.leases._usable(m.address)
            if pair not in q["offers"] and len(q["offers"])>=MAX_OFFERS:
                raise ValueError("offer capacity")
            q["offers"][pair]=True
            return frame
        if q["selected"] is None or m.options[54]!=q["selected"][0]:
            raise ValueError("reply from unselected server")
        if m.kind==NAK:
            self._clear();return frame
        if pair!=q["selected"]:raise ValueError("ACK address mismatch")
        f=self.s.f
        seconds=int.from_bytes(m.options.get(51,b""),"big")
        if (not 1<=seconds<=MAX_LEASE or m.options.get(1)!=f.subnet.netmask.packed
            or m.options.get(3,b"")[:4]!=f.router.packed):
            raise ValueError("ACK configuration mismatch")
        self.s.observe_address(owner,epoch,q["request"],str(m.address),now,
                               source="upstream",seconds=seconds,conflict_checked=conflict_checked)
        self._clear()
        return frame
