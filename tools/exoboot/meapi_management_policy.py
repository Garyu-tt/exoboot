"""Offline read-only management authorization contract.

No network listener, authentication implementation, credentials, packet
forwarding or hardware control. All identity and channel evidence must
come from a trusted local supervisor, never from request payloads.
"""
from dataclasses import dataclass
from meapi_network_model import Mode
from meapi_network_profiles import ident

MAX_SESSION_SECONDS=300
MAX_SESSIONS=4
MAX_REQUESTS=32

@dataclass(frozen=True)
class ChannelEvidence:
    principal:str
    authenticated:bool
    confidential:bool
    management_only:bool
    def __post_init__(self):
        ident(self.principal)
        if any(type(v) is not bool for v in (self.authenticated,self.confidential,self.management_only)):
            raise ValueError("boolean channel evidence required")

@dataclass(frozen=True,eq=False)
class Session:
    principal:str
    epoch:int
    lease_serial:int
    expires:int

class ManagementPolicy:
    def __init__(self,leases,allowed=()):
        self.leases=leases;self.f=leases.f;self.epoch=leases.epoch
        self.f._check(leases.owner,self.epoch)
        if type(allowed) is not tuple or len(allowed)>64:
            raise ValueError("bounded principal allowlist required")
        self.allowed=frozenset(ident(p) for p in allowed)
        self.sessions={};self.binding=None;self.now=0
    def _sync(self,now):
        if type(now) is not int or now<self.now:raise ValueError("nonmonotonic clock")
        self.now=now
        binding=None
        if (self.f.epoch==self.epoch and self.f.owner==self.leases.owner
            and self.f.mode!=Mode.ISOLATED):
            for l in self.leases.snapshot(now):
                if l.role=="ipmi" and self.f.addresses.get("ipmi")==l.address:
                    binding=(self.epoch,l.serial,l.address)
                    break
        if binding!=self.binding:
            self.sessions.clear();self.binding=binding
        for s in tuple(self.sessions):
            if now>=s.expires:del self.sessions[s]
        return binding
    def open(self,evidence,now,*,seconds=MAX_SESSION_SECONDS):
        b=self._sync(now)
        if (b is None or not isinstance(evidence,ChannelEvidence)
            or evidence.principal not in self.allowed or not evidence.authenticated
            or not evidence.confidential or not evidence.management_only):
            raise PermissionError("management channel not qualified")
        if type(seconds) is not int or not 1<=seconds<=MAX_SESSION_SECONDS:
            raise ValueError("invalid session lifetime")
        if len(self.sessions)>=MAX_SESSIONS:raise PermissionError("session capacity")
        s=Session(evidence.principal,b[0],b[1],now+seconds)
        self.sessions[s]=0
        return s
    def close(self,session,now):
        self._sync(now)
        if isinstance(session,Session):self.sessions.pop(session,None)
    def revoke(self,principal,now):
        self._sync(now)
        ident(principal)
        self.allowed=self.allowed-{principal}
        for s in tuple(self.sessions):
            if s.principal==principal:del self.sessions[s]
    def read(self,session,operation,now):
        b=self._sync(now)
        if (b is None or not isinstance(session,Session) or session not in self.sessions
            or session.principal not in self.allowed):
            raise PermissionError("inactive management session")
        if type(operation) is not str or operation not in ("health","network"):
            raise PermissionError("read-only operation not allowed")
        if self.sessions[session]>=MAX_REQUESTS:raise PermissionError("request budget exhausted")
        self.sessions[session]+=1
        if operation=="health":
            return {"scope":"reference-model","epoch":self.epoch,
                    "management_address_assigned":True,"guest":self.f.guest or "exoboot",
                    "physical_reachability_verified":False}
        return {"scope":"reference-model","mode":self.f.mode.value,
                "address":str(b[2]),"physical_reachability_verified":False}
