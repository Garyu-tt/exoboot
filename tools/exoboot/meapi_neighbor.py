"""Offline ARP resolution for the routed Ethernet facade.

One explicitly configured upstream router, not arbitrary neighbor discovery.
Frames are immutable return values; no sockets or hardware access.
A trusted supervisor must independently verify a reply before it is cached.
"""
from dataclasses import dataclass
from ipaddress import IPv4Address,IPv4Network
from struct import pack
from meapi_ethernet_abi import EthernetABI,mac_valid,decode_frame,render_frame
from meapi_network_model import Mode
from meapi_ipv4_routes import unicast

PROBE_TTL=5
NEIGHBOR_TTL=60
BROADCAST=bytes([255])*6
ARP=bytes.fromhex("0806")
HEADER=bytes.fromhex("000108000604")

@dataclass(frozen=True)
class Neighbor:
    mac:bytes
    generation:int
    expires:int

class RouterNeighbor:
    def __init__(self,service,*,uplink_mac,source_ip,router_ip,subnet,excluded_macs=()):
        self.s=service
        self.mac=uplink_mac
        self.source=IPv4Address(source_ip)
        self.router=IPv4Address(router_ip)
        net=IPv4Network(subnet)
        reserved={bytes.fromhex(m.replace(":","")) for m in service.f.macs.values()}
        if (service.f.mode not in (Mode.PROXY,Mode.NAT) or
            not mac_valid(uplink_mac) or uplink_mac in reserved or
            not unicast(self.source) or not unicast(self.router) or
            self.source==self.router or any(ip not in net or ip in
            (net.network_address,net.broadcast_address) for ip in (self.source,self.router))):
            raise ValueError("invalid upstream router configuration")
        if service.f.mode==Mode.NAT and (self.source!=service.transport.routes.uplink_ip or
                                        net.overlaps(service.f.subnet)):
            raise ValueError("NAT upstream mismatch")
        if service.f.mode==Mode.PROXY and (net!=service.f.subnet or self.router!=service.f.router):
            raise ValueError("proxy upstream mismatch")
        self.excluded=frozenset(excluded_macs)
        self.generation=None
        self.pending=None
        self.neighbor=None

    def _sync(self,owner,epoch,now):
        self.s.f._check(owner,epoch)
        if epoch!=self.s.leases.epoch:raise ValueError("stale neighbor service")
        try:token=self.s.transport.token("uplink",now)
        except ValueError:
            self.pending=None;self.neighbor=None;self.generation=None
            raise
        if self.generation!=token.generation:
            self.pending=None;self.neighbor=None;self.generation=token.generation
        if self.pending is not None and now>=self.pending:self.pending=None
        if self.neighbor and now>=self.neighbor.expires:self.neighbor=None
        # The ARP source address is separately qualified and must not be
        # borrowed from a guest or management endpoint.
        addresses={l.address for l in self.s.leases.snapshot(now)}
        addresses.update(self.s.f.addresses.values())
        addresses.update(IPv4Address(p.address) for p in self.s.f.profiles.get(
            (self.s.f.network_id,self.s.f.mode),{}).values() if p.address is not None)
        if self.source in addresses:
            self.pending=None;self.neighbor=None
            raise ValueError("ARP source overlaps local endpoint")
        return token

    def request(self,owner,epoch,now):
        self._sync(owner,epoch,now)
        if self.neighbor is not None or self.pending is not None:return None
        self.pending=now+PROBE_TTL
        return (BROADCAST+self.mac+ARP+HEADER+pack("!H",1)+self.mac+
                self.source.packed+bytes(6)+self.router.packed)

    def observe(self,owner,epoch,frame,now,*,verified=False):
        self._sync(owner,epoch,now)
        if self.pending is None or verified is not True:return False
        if not isinstance(frame,bytes) or not 42<=len(frame)<=60:return False
        mac=frame[6:12]
        reserved={bytes.fromhex(m.replace(":","")) for m in self.s.f.macs.values()}
        if (not mac_valid(mac) or mac==self.mac or mac in reserved or mac in self.excluded or
            frame[:6]!=self.mac or frame[12:22]!=ARP+HEADER+pack("!H",2) or
            frame[22:28]!=mac or frame[28:32]!=self.router.packed or
            frame[32:38]!=self.mac or frame[38:42]!=self.source.packed):
            return False
        self.neighbor=Neighbor(mac,self.generation,now+NEIGHBOR_TTL)
        self.pending=None
        return True

    def lookup(self,owner,epoch,now):
        self._sync(owner,epoch,now)
        return self.neighbor.mac if self.neighbor else None

class DynamicEthernetABI(EthernetABI):
    """Same guest frames, one dynamically resolved upstream router.

    Inherited send/receive use the existing queues. No packet is drained
    toward an unresolved or expired router. No gratuitous ARP learning.
    """
    def __init__(self,service,*,gateway_mac,uplink_mac,source_ip,router_ip,subnet):
        if service.f.mode not in (Mode.NAT,Mode.PROXY):raise ValueError("routed mode only")
        self.s=service;self.mode=service.f.mode
        reserved={bytes.fromhex(m.replace(":","")) for m in service.f.macs.values()}
        if not mac_valid(gateway_mac) or gateway_mac==uplink_mac or gateway_mac in reserved:
            raise ValueError("invalid guest gateway MAC")
        self.gateway=gateway_mac;self.uplink=uplink_mac
        self.resolver=RouterNeighbor(service,uplink_mac=uplink_mac,source_ip=source_ip,
                                     router_ip=router_ip,subnet=subnet,excluded_macs=(gateway_mac,))

    def ingest(self,owner,epoch,frame,now):
        peer=self.resolver.lookup(owner,epoch,now)
        if peer is None or peer==self.gateway:return False
        token=self._token(owner,epoch,now)
        try:p=decode_frame(frame,peer,self.uplink,echo_reply=True)
        except ValueError:return False
        return self.s.transport.ingest(token,p,now)

    def drain(self,owner,epoch,now):
        peer=self.resolver.lookup(owner,epoch,now)
        if peer is None or peer==self.gateway:return None
        token=self._token(owner,epoch,now)
        p=self.s.transport.receive(token,now)
        return None if p is None else render_frame(p,self.uplink,peer)
