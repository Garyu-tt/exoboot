"""Offline guest Ethernet lifecycle facade over the existing MEAPI fabric.

No sockets, credentials, DHCP packets, OS drivers or hardware operations.
A trusted serialized supervisor reports address assignment separately.
Guest handles are local lifecycle objects, not an authentication mechanism.
"""
from dataclasses import dataclass
from meapi_network_model import GUESTS,Mode
from meapi_address_leases import AddressLeases
from meapi_network_transport import NetworkTransport


@dataclass(frozen=True)
class GuestNIC:
    role: str
    mac: str
    revision: int


class GuestNICService:
    def __init__(self, leases, *, uplink_ip=None):
        if not isinstance(leases,AddressLeases):
            raise ValueError("lease coordinator required")
        self.leases=leases
        self.f=leases.f
        self.transport=NetworkTransport(leases,uplink_ip=uplink_ip)
        self.handle=None
        self.signature=None
        self.now=0

    def _sync(self,now):
        if type(now) is not int or now<self.now:
            raise ValueError("nonmonotonic clock")
        self.now=now
        f=self.f
        live=f.owner==self.leases.owner and f.epoch==self.leases.epoch
        sig=(live,f.topology_revision,f.guest)
        if sig!=self.signature:
            self.signature=sig
            self.handle=None
        if live:
            self.leases.expire(now)
        return live

    def open(self,role,now):
        if not self._sync(now) or role not in GUESTS or role!=self.f.guest:
            raise ValueError("inactive guest NIC")
        if self.handle is None:
            self.handle=GuestNIC(role,self.f.macs[role],self.f.topology_revision)
        return self.handle

    def _check(self,nic,now):
        if not self._sync(now) or nic is None or nic is not self.handle:
            raise ValueError("stale guest NIC")

    def status(self,nic,now):
        self._check(nic,now)
        f=self.f
        # A cable may be present before DHCP. Isolated mode may have a
        # local address, but does not claim a usable upstream data path.
        lease=self.leases.leases.get(nic.role)
        valid=lease is not None and f.addresses.get(nic.role)==lease.address
        carrier=f.mode!=Mode.ISOLATED and f.network_id is not None
        return {"role":nic.role,"mac":nic.mac,"media":"ethernet",
                "model_carrier":carrier,"mode":f.mode.value,
                "address":str(lease.address) if valid else None,
                "address_source":lease.source if valid else None,
                "address_state":"assigned" if valid else "unassigned",
                "subnet":str(f.subnet) if f.subnet else None,
                "gateway":str(f.router) if f.router else None,
                "address_method":"static" if f.profile(nic.role).address is not None else "dhcp",
                "data_ready":carrier and valid}

    def request_address(self,nic,now):
        self._check(nic,now)
        # Only a local modeled request; guest does not assert conflict
        # evidence or choose an address authority.
        return self.leases.request(nic.role,now)

    def observe_address(self,owner,epoch,request,address,now,*,source,
                        conflict_checked=False,seconds=None):
        self.f._check(owner,epoch)
        if not self._sync(now):
            raise ValueError("stale address service")
        if self.handle is None or getattr(request,"role",None)!=self.handle.role:
            raise ValueError("inactive guest request")
        return self.leases.accept(request,address,now,source=source,
                                  conflict_checked=conflict_checked,seconds=seconds)

    def send(self,nic,packet,now):
        if not self.status(nic,now)["data_ready"]:
            return False
        return self.transport.submit(self.transport.token(nic.role,now),packet,now)

    def receive(self,nic,now):
        if not self.status(nic,now)["data_ready"]:
            return None
        return self.transport.receive(self.transport.token(nic.role,now),now)
