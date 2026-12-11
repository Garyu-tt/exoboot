"""Offline Ethernet frame facade for the existing MEAPI data transport.

Bridge preserves accepted frames. Routed path supports a bounded IPv4/UDP, TCP and ICMP Echo
subset with supervisor-supplied next-hop MACs. No sockets, ARP discovery,
DHCP, TCP connection tracking, DMA or physical NIC operations. Callers serialize access and
use this facade exclusively for its transport queues.
"""
from struct import unpack_from
from meapi_dhcp_bootstrap import checksum
from meapi_network_model import Mode
from meapi_guest_nic import GuestNICService
from meapi_network_transport import Packet,MAX_PAYLOAD
from meapi_ipv4_routes import Tuple4

def mac_valid(m):
    return isinstance(m,bytes) and len(m)==6 and m!=bytes(6) and not m[0]&1

def decode_frame(frame,src,dst,*,echo_reply=None):
    if (not isinstance(frame,bytes) or not 42<=len(frame)<=1514 or
        frame[:6]!=dst or frame[6:12]!=src or frame[12:14]!=b"\x08\x00"):
        raise ValueError("invalid routed Ethernet envelope")
    ip=frame[14:]
    total=int.from_bytes(ip[2:4],"big")
    if (ip[0]!=0x45 or ip[9] not in (1,6,17) or not 28<=total<=min(len(ip),MAX_PAYLOAD)
        or ip[8]<=1 or int.from_bytes(ip[6:8],"big")&0xbfff or checksum(ip[:20])):
        raise ValueError("unsupported routed IPv4 packet")
    ip=ip[:total];segment=ip[20:]
    protocol={1:"icmp_echo",6:"tcp",17:"udp"}[ip[9]]
    pseudo=ip[12:20]+bytes((0,ip[9]))+len(segment).to_bytes(2,"big")
    if protocol=="udp":
        sport,dport,length,cs=unpack_from("!HHHH",segment)
        if length!=len(segment) or sport in (67,68) or dport in (67,68):
            raise ValueError("invalid UDP data packet")
        if cs and checksum(pseudo+segment):
            raise ValueError("invalid UDP checksum")
    elif protocol=="icmp_echo":
        kind,code=segment[:2]
        if kind not in (0,8) or code or checksum(segment):
            raise ValueError("unsupported ICMP Echo message")
        if echo_reply is not None and (kind==0)!=echo_reply:
            raise ValueError("ICMP Echo direction mismatch")
        ident,seq=unpack_from("!HH",segment,4)
        sport,dport=(seq,ident) if kind==0 else (ident,seq)
    else:
        if len(segment)<20:raise ValueError("short TCP header")
        sport,dport=unpack_from("!HH",segment)
        header=(segment[12]>>4)*4
        if not 20<=header<=len(segment):
            raise ValueError("invalid TCP header length")
        # TCP option framing only; preserve unknown well-formed options.
        pos=20
        while pos<header:
            kind=segment[pos]
            if kind==0:
                if any(segment[pos+1:header]):raise ValueError("TCP EOL padding")
                break
            if kind==1:pos+=1;continue
            if pos+1>=header or not 2<=segment[pos+1]<=header-pos:
                raise ValueError("invalid TCP option")
            pos+=segment[pos+1]
        if checksum(pseudo+segment):raise ValueError("invalid TCP checksum")
    endpoint=Tuple4(protocol,ip[12:16],sport,ip[16:20],dport)
    return Packet(endpoint,ip)

def decode_udp(frame,src,dst):
    packet=decode_frame(frame,src,dst)
    if packet.endpoint.protocol!="udp":raise ValueError("UDP required")
    return packet

def render_frame(packet,src,dst):
    # Preserve the complete original segment, including TCP flags, sequence
    # and options. The transport supplies only a translated endpoint tuple.
    ip=bytearray(packet.payload)
    e=packet.endpoint
    ip[8]-=1
    ip[12:16]=e.source.packed;ip[16:20]=e.destination.packed
    if e.protocol=="icmp_echo":
        ident,seq=(e.dport,e.sport) if ip[20]==0 else (e.sport,e.dport)
        ip[24:26]=ident.to_bytes(2,"big");ip[26:28]=seq.to_bytes(2,"big")
    else:
        ip[20:22]=e.sport.to_bytes(2,"big");ip[22:24]=e.dport.to_bytes(2,"big")
    ip[10:12]=bytes(2);ip[10:12]=checksum(bytes(ip[:20])).to_bytes(2,"big")
    offset={"udp":26,"tcp":36,"icmp_echo":22}[e.protocol]
    ip[offset:offset+2]=bytes(2)
    pseudo=b"" if e.protocol=="icmp_echo" else bytes(ip[12:20])+bytes((0,ip[9]))+(len(ip)-20).to_bytes(2,"big")
    cs=checksum(pseudo+bytes(ip[20:]))
    if e.protocol=="udp" and not cs:cs=65535
    ip[offset:offset+2]=cs.to_bytes(2,"big")
    return dst+src+b"\x08\x00"+bytes(ip)

def render_udp(packet,src,dst):
    if packet.endpoint.protocol!="udp":raise ValueError("UDP required")
    return render_frame(packet,src,dst)

class EthernetABI:
    def __init__(self,service,*,gateway_mac=None,uplink_mac=None,peer_mac=None):
        if not isinstance(service,GuestNICService):raise ValueError("guest service required")
        self.s=service
        self.mode=service.f.mode
        if self.mode in (Mode.PROXY,Mode.NAT):
            macs=(gateway_mac,uplink_mac,peer_mac)
            reserved={bytes.fromhex(m.replace(":","")) for m in service.f.macs.values()}
            if not all(mac_valid(m) for m in macs) or len(set(macs))!=3 or reserved.intersection(macs):
                raise ValueError("distinct qualified MACs required")
        elif any(m is not None for m in (gateway_mac,uplink_mac,peer_mac)):
            raise ValueError("unexpected routed MACs")
        self.gateway=gateway_mac;self.uplink=uplink_mac;self.peer=peer_mac

    def send(self,nic,frame,now):
        if not self.s.status(nic,now)["data_ready"]:return False
        if self.mode==Mode.BRIDGE:return self.s.send(nic,frame,now)
        try:p=decode_frame(frame,bytes.fromhex(nic.mac.replace(":","")),self.gateway,echo_reply=False)
        except ValueError:return False
        return self.s.send(nic,p,now)

    def receive(self,nic,now):
        p=self.s.receive(nic,now)
        if p is None or self.mode==Mode.BRIDGE:return p
        return render_frame(p,self.gateway,bytes.fromhex(nic.mac.replace(":","")))

    def _token(self,owner,epoch,now):
        self.s.f._check(owner,epoch)
        if epoch!=self.s.leases.epoch:raise ValueError("stale transport")
        return self.s.transport.token("uplink",now)

    def ingest(self,owner,epoch,frame,now):
        token=self._token(owner,epoch,now)
        if self.mode==Mode.BRIDGE:return self.s.transport.ingest(token,frame,now)
        try:p=decode_frame(frame,self.peer,self.uplink,echo_reply=True)
        except ValueError:return False
        return self.s.transport.ingest(token,p,now)

    def drain(self,owner,epoch,now):
        token=self._token(owner,epoch,now)
        p=self.s.transport.receive(token,now)
        if p is None or self.mode==Mode.BRIDGE:return p
        return render_frame(p,self.uplink,self.peer)
