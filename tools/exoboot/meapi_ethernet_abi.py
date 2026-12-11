"""Offline Ethernet frame facade for the existing MEAPI data transport.

Bridge preserves accepted frames. Routed path supports a bounded IPv4/UDP
subset with supervisor-supplied next-hop MACs. No sockets, ARP discovery,
DHCP, TCP, DMA or physical NIC operations. Callers serialize access and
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

def decode_udp(frame,src,dst):
    if (not isinstance(frame,bytes) or not 42<=len(frame)<=1514 or
        frame[:6]!=dst or frame[6:12]!=src or frame[12:14]!=b"\x08\x00"):
        raise ValueError("invalid routed Ethernet envelope")
    ip=frame[14:]
    total=int.from_bytes(ip[2:4],"big")
    if (ip[0]!=0x45 or ip[9]!=17 or not 28<=total<=min(len(ip),MAX_PAYLOAD)
        or ip[8]<=1 or int.from_bytes(ip[6:8],"big")&0xbfff or checksum(ip[:20])):
        raise ValueError("unsupported routed IPv4 packet")
    ip=ip[:total];udp=ip[20:]
    sport,dport,length,cs=unpack_from("!HHHH",udp)
    if length!=len(udp) or sport in (67,68) or dport in (67,68):
        raise ValueError("invalid UDP data packet")
    if cs and checksum(ip[12:20]+b"\0\x11"+udp[4:6]+udp):
        raise ValueError("invalid UDP checksum")
    endpoint=Tuple4("udp",ip[12:16],sport,ip[16:20],dport)
    return Packet(endpoint,ip)

def render_udp(packet,src,dst):
    # The existing route transport changes the tuple, not the datagram
    # bytes. Keep header fields and payload, update only routed fields.
    ip=bytearray(packet.payload)
    e=packet.endpoint
    ip[8]-=1
    ip[12:16]=e.source.packed;ip[16:20]=e.destination.packed
    ip[20:22]=e.sport.to_bytes(2,"big");ip[22:24]=e.dport.to_bytes(2,"big")
    ip[10:12]=bytes(2);ip[10:12]=checksum(bytes(ip[:20])).to_bytes(2,"big")
    ip[26:28]=bytes(2)
    cs=checksum(bytes(ip[12:20])+b"\0\x11"+bytes(ip[24:26])+bytes(ip[20:]))
    ip[26:28]=(cs or 65535).to_bytes(2,"big")
    return dst+src+b"\x08\x00"+bytes(ip)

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
        try:p=decode_udp(frame,bytes.fromhex(nic.mac.replace(":","")),self.gateway)
        except ValueError:return False
        return self.s.send(nic,p,now)

    def receive(self,nic,now):
        p=self.s.receive(nic,now)
        if p is None or self.mode==Mode.BRIDGE:return p
        return render_udp(p,self.gateway,bytes.fromhex(nic.mac.replace(":","")))

    def _token(self,owner,epoch,now):
        self.s.f._check(owner,epoch)
        if epoch!=self.s.leases.epoch:raise ValueError("stale transport")
        return self.s.transport.token("uplink",now)

    def ingest(self,owner,epoch,frame,now):
        token=self._token(owner,epoch,now)
        if self.mode==Mode.BRIDGE:return self.s.transport.ingest(token,frame,now)
        try:p=decode_udp(frame,self.peer,self.uplink)
        except ValueError:return False
        return self.s.transport.ingest(token,p,now)

    def drain(self,owner,epoch,now):
        token=self._token(owner,epoch,now)
        p=self.s.transport.receive(token,now)
        if p is None or self.mode==Mode.BRIDGE:return p
        return render_udp(p,self.uplink,self.peer)
