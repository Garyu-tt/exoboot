"""Pure IPv4 lease coordinator; not a DHCP server or network client.

Calls serialized by the supervisor. Owner, clock and upstream/conflict evidence
are supplied by a trusted backend. No socket, interface or radio operations.
"""
from dataclasses import dataclass
from ipaddress import IPv4Address
from itertools import islice
from meapi_network_model import Mode,ROLES

MAX_LEASE=86400
MAX_POOL=4096

@dataclass(frozen=True)
class Lease:
    role:str
    address:IPv4Address
    expires:int|None
    source:str
    serial:int

@dataclass(frozen=True)
class Request:
    role:str
    epoch:int
    topology:int
    serial:int

class AddressLeases:
    def __init__(self,fabric,owner,epoch,*,pool=()):
        fabric._check(owner,epoch)
        if fabric.subnet is None:raise ValueError("attach a network first")
        self.f=fabric;self.owner=owner;self.epoch=epoch
        self.topology=fabric.topology_revision
        self.leases={};self.pending={};self.serial=0;self.last_now=0
        self.pool=tuple(IPv4Address(x) for x in islice(pool,MAX_POOL+1))
        if len(self.pool)>MAX_POOL or len(set(self.pool))!=len(self.pool):
            raise ValueError("invalid address pool")
        if self.pool and fabric.mode not in (Mode.NAT,Mode.ISOLATED):
            raise ValueError("local allocation prohibited on upstream LAN")
        for ip in self.pool:self._usable(ip)
        if fabric.addresses:raise ValueError("lease coordinator requires fresh address state")
    def _usable(self,ip):
        if ip not in self.f.subnet or ip in (self.f.subnet.network_address,self.f.subnet.broadcast_address,self.f.router):
            raise ValueError("unusable address")
    def _sync(self,now):
        self.f._check(self.owner,self.epoch)
        if type(now) is not int or now<self.last_now:raise ValueError("nonmonotonic clock")
        self.last_now=now
        if self.topology!=self.f.topology_revision:
            # IPMI lease survives guest changes; guest requests never do.
            self.pending={k:v for k,v in self.pending.items() if k=="ipmi"}
            self.topology=self.f.topology_revision
        profiles=self.f.profiles.get((self.f.network_id,self.f.mode),{})
        for role,l in list(self.leases.items()):
            p=self.f.profile(role)
            reserved_elsewhere=any(k!=role and v.address is not None and IPv4Address(v.address)==l.address
                                   for k,v in profiles.items())
            if (reserved_elsewhere
                or (p.gateway is not None and IPv4Address(p.gateway)!=self.f.router)
                or (l.expires is not None and now>=l.expires)
                or (p.address is not None and IPv4Address(p.address)!=l.address)
                or (p.address is None and l.source=="static")
                or (p.address is not None and l.source!="static")):
                self._remove(role)
    def _remove(self,role):
        l=self.leases.pop(role,None)
        if l and self.f.addresses.get(role)==l.address:self.f.addresses.pop(role,None)
        self.pending.pop(role,None)
    def request(self,role,now):
        self._sync(now)
        if role not in self.f.active_roles:raise ValueError("inactive endpoint")
        self.serial+=1
        req=Request(role,self.epoch,self.topology,self.serial)
        self.pending[role]=req
        return req
    def _check_request(self,req,now):
        self._sync(now)
        if (not isinstance(req,Request) or self.pending.get(req.role)!=req
            or req.epoch!=self.epoch or req.role not in self.f.active_roles
            or (req.role!="ipmi" and req.topology!=self.topology)):
            raise ValueError("stale address request")
    def _available(self,role,ip):
        self._usable(ip)
        profiles=self.f.profiles.get((self.f.network_id,self.f.mode),{})
        return (not any(k!=role and p.address is not None and IPv4Address(p.address)==ip
                        for k,p in profiles.items())
                and not any(k!=role and l.address==ip for k,l in self.leases.items())
                and not any(k!=role and a==ip for k,a in self.f.addresses.items()))
    def accept(self,req,address,now,*,source,conflict_checked=False,seconds=None):
        self._check_request(req,now)
        p=self.f.profile(req.role);ip=IPv4Address(address)
        expected=("static" if p.address is not None else
                  "local" if self.f.mode in (Mode.NAT,Mode.ISOLATED) else "upstream")
        if source!=expected:raise ValueError("wrong address authority")
        if conflict_checked is not True:raise ValueError("conflict evidence required")
        if source=="static":
            if seconds is not None or ip!=IPv4Address(p.address):raise ValueError("invalid static assignment")
            expires=None
        else:
            if type(seconds) is not int or not 1<=seconds<=MAX_LEASE:raise ValueError("invalid lease lifetime")
            if source=="local" and ip not in self.pool:raise ValueError("address outside managed pool")
            expires=now+seconds
        if not self._available(req.role,ip):raise ValueError("address already reserved")
        self.f.assign(self.owner,self.epoch,req.role,str(ip),conflict_checked=True)
        lease=Lease(req.role,ip,expires,source,req.serial)
        self.leases[req.role]=lease;del self.pending[req.role]
        return lease
    def candidate(self,req,now):
        self._check_request(req,now)
        p=self.f.profile(req.role)
        if p.address is not None:return IPv4Address(p.address)
        if self.f.mode not in (Mode.NAT,Mode.ISOLATED):
            raise ValueError("upstream assignment required")
        old=self.leases.get(req.role)
        if old and old.address in self.pool and self._available(req.role,old.address):return old.address
        return next((ip for ip in self.pool if self._available(req.role,ip)),None)
    def expire(self,now):
        self._sync(now)
    def release(self,role,now):
        self._sync(now)
        if role not in ROLES:raise ValueError("unknown endpoint")
        self._remove(role)
    def snapshot(self,now):
        self._sync(now)
        return tuple(self.leases[k] for k in ROLES if k in self.leases)
