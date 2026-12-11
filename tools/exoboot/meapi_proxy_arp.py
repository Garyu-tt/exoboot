"""Offline proxy-ARP decision model for explicitly assigned guest IPv4 addresses.

No socket, packet injection, hardware I/O, neighbor learning or live network
configuration. The future authorized backend must own the uplink, enforce
port isolation and provide verified address/lease evidence.
"""
from dataclasses import dataclass
from ipaddress import IPv4Address
from meapi_network_model import Mode

@dataclass(frozen=True)
class ProxyBinding:
    address:IPv4Address
    role:str
    uplink_mac:bytes
    epoch:int
    topology:int
    lease_serial:int

class ProxyArp:
    def __init__(self,leases,uplink_mac):
        if (not isinstance(uplink_mac,bytes) or len(uplink_mac)!=6
            or uplink_mac==bytes(6) or uplink_mac[0]&1):
            raise ValueError("valid physical unicast MAC required")
        self.leases=leases
        self.fabric=leases.f
        self.epoch=leases.epoch
        self.mac=uplink_mac
        if uplink_mac in (bytes.fromhex(v.replace(":","")) for v in self.fabric.macs.values()):
            raise ValueError("uplink and virtual MACs must differ")
    def _bindings(self,now):
        f=self.fabric
        if f.epoch!=self.epoch or f.owner!=self.leases.owner or f.mode!=Mode.PROXY:
            return ()
        return tuple(ProxyBinding(l.address,l.role,self.mac,f.epoch,f.topology_revision,l.serial)
            for l in self.leases.snapshot(now)
            if l.role!="ipmi" and l.role in f.active_roles
            and f.addresses.get(l.role)==l.address
            and l.source in ("upstream","static"))
    def lookup(self,target,now):
        """Return only an authorized local guest binding, not a wire reply."""
        ip=IPv4Address(target)
        return next((b for b in self._bindings(now) if b.address==ip),None)
    def decision(self,sender,target,now):
        """Evaluate a synthetic ARP query; never claim unknown or IPMI IPs."""
        sender=IPv4Address(sender);target=IPv4Address(target)
        binding=self.lookup(target,now)
        if binding is None:return None
        f=self.fabric
        if (sender not in f.subnet or sender in
            (f.subnet.network_address,f.subnet.broadcast_address,target)
            or sender in f.addresses.values()):
            return None
        return binding
    def current(self,binding,now):
        """Recheck immediately before a future backend acts on a decision."""
        if not isinstance(binding,ProxyBinding):return False
        return self.lookup(binding.address,now)==binding
