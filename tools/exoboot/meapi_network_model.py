"""Pure reference model for MEAPI Network Fabric. No sockets, USB or driver I/O."""
from dataclasses import dataclass
from ipaddress import IPv4Address,IPv4Network
from enum import Enum
from hashlib import sha256

ROLES=("ipmi","horizon","windows","linux")
GUESTS=ROLES[1:]
class Mode(str,Enum):
    BRIDGE="bridge"
    PROXY="proxy"
    NAT="nat"
    ISOLATED="isolated"

@dataclass(frozen=True)
class Evidence:
    four_address:bool=False
    proxy_validated:bool=False
    upstream:bool=False
    def __post_init__(self):
        if any(type(v) is not bool for v in (self.four_address,self.proxy_validated,self.upstream)):
            raise ValueError("evidence must be boolean")

def select_mode(evidence,requested="auto"):
    supported={Mode.ISOLATED}
    if evidence.upstream:
        supported.add(Mode.NAT)
        if evidence.proxy_validated:supported.add(Mode.PROXY)
        if evidence.four_address:supported.add(Mode.BRIDGE)
    if requested=="auto":
        return next(m for m in (Mode.BRIDGE,Mode.PROXY,Mode.NAT,Mode.ISOLATED) if m in supported)
    m=Mode(requested)
    if m not in supported:raise ValueError("mode not qualified")
    return m

@dataclass(frozen=True)
class IPv4Profile:
    address:str|None=None
    gateway:str|None=None
    def __post_init__(self):
        if self.address is None:
            if self.gateway is not None:raise ValueError("DHCP cannot specify static gateway")
        else:
            IPv4Address(self.address)
            if self.gateway is not None:IPv4Address(self.gateway)

class Fabric:
    def __init__(self,device_id:bytes):
        if not isinstance(device_id,bytes) or len(device_id)<16:raise ValueError("stable device identifier required")
        self.macs={}
        for role in ROLES:
            data=bytearray(sha256(b"MEAPI-NIC-v1"+device_id+role.encode()).digest()[:6])
            data[0]=(data[0]&0xfc)|2
            self.macs[role]=":".join(f"{x:02x}" for x in data)
        if len(set(self.macs.values()))!=len(ROLES):raise ValueError("MAC collision")
        self.profiles={};self.guest=None;self.owner=None
        self.epoch=0;self.topology_revision=0;self.network_id=None;self.mode=Mode.ISOLATED
        self.subnet=None;self.router=None;self.addresses={}
    def claim(self,owner):
        if not isinstance(owner,str) or not owner:raise ValueError("owner required")
        if self.owner is not None:raise RuntimeError("physical adapter already owned")
        self.owner=owner;self.epoch+=1
        return self.epoch
    def _check(self,owner,epoch):
        if self.owner is None or self.owner!=owner or type(epoch) is not int or epoch!=self.epoch:
            raise RuntimeError("stale or foreign physical owner")
    def release(self,owner,epoch):
        self._check(owner,epoch)
        self.owner=None;self.epoch+=1;self.network_id=None
        self.mode=Mode.ISOLATED;self.subnet=None;self.router=None;self.addresses={}
    @property
    def active_roles(self):
        return ("ipmi",) if self.guest is None else ("ipmi",self.guest)
    def activate(self,guest):
        if guest is not None and guest not in GUESTS:raise ValueError("unknown guest")
        if self.guest!=guest:
            if self.guest is not None:self.addresses.pop(self.guest,None)
            self.guest=guest;self.topology_revision+=1
    def set_profile(self,network_id,mode,role,profile):
        if not isinstance(network_id,str) or not network_id or len(network_id)>128 or role not in ROLES or not isinstance(profile,IPv4Profile):
            raise ValueError("invalid network profile")
        mode=Mode(mode)
        scope=(network_id,mode)
        current=self.profiles.get(scope,{})
        if profile.address is not None and any(p.address==profile.address for k,p in current.items() if k!=role):
            raise ValueError("duplicate static address")
        self.profiles[scope]={**current,role:profile}
        if scope==(self.network_id,self.mode):self.addresses.pop(role,None)
    def attach(self,owner,epoch,network_id,evidence,subnet=None,router=None,requested="auto"):
        self._check(owner,epoch)
        if not isinstance(network_id,str) or not network_id or len(network_id)>128:raise ValueError("network identity required")
        mode=select_mode(evidence,requested)
        net=IPv4Network(subnet) if subnet is not None else None
        gw=IPv4Address(router) if router is not None else None
        if net is None or net.prefixlen>30:raise ValueError("usable IPv4 subnet required")
        if gw is not None and (gw not in net or gw in (net.network_address,net.broadcast_address)):
            raise ValueError("gateway outside usable subnet")
        if mode!=Mode.ISOLATED and gw is None:raise ValueError("gateway required")
        if mode==Mode.ISOLATED and gw is not None:raise ValueError("isolated network has no uplink gateway")
        self.network_id=network_id;self.mode=mode;self.subnet=net;self.router=gw
        self.addresses={};self.epoch+=1
        return self.epoch
    def profile(self,role):
        if role not in ROLES:raise ValueError("unknown endpoint")
        return self.profiles.get((self.network_id,self.mode),{}).get(role,IPv4Profile())
    def assign(self,owner,epoch,role,address,*,conflict_checked=False):
        self._check(owner,epoch)
        if role not in self.active_roles or self.subnet is None:raise ValueError("inactive endpoint")
        if conflict_checked is not True:raise ValueError("address conflict check required")
        ip=IPv4Address(address);p=self.profile(role)
        if ip not in self.subnet or ip in (self.subnet.network_address,self.subnet.broadcast_address,self.router):
            raise ValueError("unusable endpoint address")
        if p.address is not None and ip!=IPv4Address(p.address):raise ValueError("static address mismatch")
        if p.gateway is not None and IPv4Address(p.gateway)!=self.router:raise ValueError("static gateway mismatch")
        reserved=self.profiles.get((self.network_id,self.mode),{})
        if any(k!=role and v.address is not None and IPv4Address(v.address)==ip for k,v in reserved.items()):
            raise ValueError("address reserved for another endpoint")
        if any(k!=role and v==ip for k,v in self.addresses.items()):raise ValueError("duplicate live address")
        self.addresses[role]=ip
    def status(self):
        return {"mode":self.mode.value,"epoch":self.epoch,"network":self.network_id,
                "endpoints":[{"role":k,"mac":self.macs[k],"active":k in self.active_roles,
                    "address":str(self.addresses[k]) if k in self.addresses else None}
                    for k in ROLES]}
