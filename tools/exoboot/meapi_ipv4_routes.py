"""Offline IPv4 forwarding/NAPT flow policy; no packet or device I/O.

Trusted supervisor supplies endpoint identity, address evidence and clock.
This model handles TCP/UDP and ICMP Echo tuples, not TCP state or wire I/O.
No management forwarding, inbound port forwarding or actual firewall.
"""
from dataclasses import dataclass
from ipaddress import IPv4Address,IPv4Network
from meapi_network_model import Mode

MAX_FLOWS=128
FIRST_PORT=49152
LAST_PORT=65535
IDLE={"tcp":300,"udp":60,"icmp_echo":30}

def unicast(ip):
    return not (ip.is_unspecified or ip.is_multicast or ip.is_loopback
                or ip.is_link_local or ip.is_reserved or int(ip)==0xffffffff
                or ip in IPv4Network("0.0.0.0/8"))

@dataclass(frozen=True)
class Tuple4:
    protocol:str
    source:IPv4Address
    sport:int
    destination:IPv4Address
    dport:int
    def __post_init__(self):
        if self.protocol not in IDLE:raise ValueError("unsupported protocol")
        for field in ("source","destination"):
            value=IPv4Address(getattr(self,field))
            if not unicast(value):raise ValueError("unicast IPv4 required")
            object.__setattr__(self,field,value)
        # For Echo requests: identifier, sequence. Replies reverse the pair.
        # Both ICMP fields may legally be zero; TCP/UDP ports may not.
        minimum=0 if self.protocol=="icmp_echo" else 1
        if any(type(n) is not int or not minimum<=n<=65535 for n in (self.sport,self.dport)):
            raise ValueError("invalid transport tuple field")
    def reverse(self):
        return Tuple4(self.protocol,self.destination,self.dport,self.source,self.sport)

@dataclass(frozen=True)
class Forwarding:
    role:str
    original:Tuple4
    external:Tuple4
    epoch:int
    topology:int
    serial:int

class IPv4Routes:
    def __init__(self,leases,*,uplink_ip=None,capacity=MAX_FLOWS):
        self.leases=leases;self.f=leases.f;self.epoch=leases.epoch
        self.f._check(leases.owner,self.epoch)
        if self.f.mode not in (Mode.NAT,Mode.PROXY):raise ValueError("routed mode required")
        if type(capacity) is not int or not 1<=capacity<=MAX_FLOWS:raise ValueError("invalid capacity")
        self.capacity=capacity
        self.uplink_ip=IPv4Address(uplink_ip) if uplink_ip is not None else None
        if self.f.mode==Mode.NAT:
            if self.uplink_ip is None or not unicast(self.uplink_ip) or self.uplink_ip in self.f.subnet:
                raise ValueError("distinct qualified NAT uplink address required")
        elif self.uplink_ip is not None:raise ValueError("proxy preserves guest source IP")
        self.flows={};self.next_port=FIRST_PORT
        self.topology=self.f.topology_revision
        self.last_now=0
    def _sync(self,now):
        if type(now) is not int or now<self.last_now:raise ValueError("nonmonotonic clock")
        self.last_now=now
        f=self.f
        if f.epoch!=self.epoch or f.owner!=self.leases.owner:
            self.flows.clear();return {}
        active={l.role:l for l in self.leases.snapshot(now)
                if l.role!="ipmi" and l.role in f.active_roles and f.addresses.get(l.role)==l.address}
        if self.topology!=f.topology_revision:
            self.flows.clear();self.topology=f.topology_revision
        for key,(flow,expires) in list(self.flows.items()):
            lease=active.get(flow.role)
            if now>=expires or lease is None or lease.serial!=flow.serial or lease.address!=flow.original.source:
                del self.flows[key]
        return active
    def outbound(self,role,packet,now):
        active=self._sync(now)
        lease=active.get(role)
        if lease is None or not isinstance(packet,Tuple4) or packet.source!=lease.address:return None
        f=self.f
        # No traffic toward local endpoints, including inactive reservations,
        # or the internal gateway. Proxy permits other same-LAN peers.
        reserved={l.address for l in self.leases.snapshot(now)}
        reserved.update(IPv4Address(p.address) for p in f.profiles.get((f.network_id,f.mode),{}).values()
                        if p.address is not None)
        if packet.destination in reserved or packet.destination in (
            f.subnet.network_address,f.subnet.broadcast_address,f.router,self.uplink_ip):
            return None
        if f.mode==Mode.NAT and packet.destination in f.subnet:return None
        key=(role,packet)
        old=self.flows.get(key)
        if old is not None:
            self.flows[key]=(old[0],now+IDLE[packet.protocol]);return old[0]
        if len(self.flows)>=self.capacity:return None
        external=packet
        if f.mode==Mode.NAT:
            # No port reuse within this coordinator. Fail closed at exhaustion;
            # a future live backend must implement safe port quarantine.
            if self.next_port>LAST_PORT:return None
            external=Tuple4(packet.protocol,self.uplink_ip,self.next_port,packet.destination,packet.dport)
            self.next_port+=1
        flow=Forwarding(role,packet,external,self.epoch,self.topology,lease.serial)
        self.flows[key]=(flow,now+IDLE[packet.protocol]);return flow
    def inbound(self,packet,now):
        self._sync(now)
        if not isinstance(packet,Tuple4):return None
        for key,(flow,_) in self.flows.items():
            if packet==flow.external.reverse():
                # Return translation only for exact reverse peer tuple.
                self.flows[key]=(flow,now+IDLE[packet.protocol])
                return flow.role,flow.original.reverse()
        return None
    def expire(self,now):
        self._sync(now)
