"""Shared non-secret WLAN profile snapshot for the reference supervisor.

Single local writer; explicit path. No credential retrieval, radio operations,
connection activation, remote service, or live OS settings changes.
"""
from dataclasses import dataclass,field
from pathlib import Path
from uuid import UUID
import json
import os
import tempfile
from meapi_network_model import Fabric,Mode,ROLES,IPv4Profile

MAX_BYTES=262144
MAX_NETWORKS=64
MAX_ENDPOINTS=16
SECURITY=("open","wpa2-personal","wpa3-personal","enterprise")

def ident(value):
    if not isinstance(value,str) or len(value)!=36:
        raise ValueError("canonical UUID required")
    u=UUID(value)
    if str(u)!=value or not u.int:raise ValueError("canonical nonzero UUID required")
    return value

def exact(obj,keys):
    if type(obj) is not dict or set(obj)!=set(keys):
        raise ValueError("unexpected profile fields")
    return obj

def unique_object(pairs):
    obj={}
    for k,v in pairs:
        if k in obj:raise ValueError("duplicate JSON field")
        obj[k]=v
    return obj

@dataclass(frozen=True)
class EndpointProfile:
    mode:Mode
    role:str
    ipv4:IPv4Profile
    def __post_init__(self):
        object.__setattr__(self,"mode",Mode(self.mode))
        if self.role not in ROLES or not isinstance(self.ipv4,IPv4Profile):
            raise ValueError("invalid endpoint")
        if any(v is not None and not isinstance(v,str) for v in (self.ipv4.address,self.ipv4.gateway)):
            raise ValueError("invalid IPv4 representation")
    def record(self):
        return {"mode":self.mode.value,"role":self.role,
                "address":self.ipv4.address,"gateway":self.ipv4.gateway}

@dataclass(frozen=True)
class NetworkProfile:
    network_id:str
    ssid_hex:str
    security:str
    credential_ref:str|None=field(default=None,repr=False)
    priority:int=0
    auto_connect:bool=False
    endpoints:tuple=()
    def __post_init__(self):
        ident(self.network_id)
        if not isinstance(self.ssid_hex,str) or not 2<=len(self.ssid_hex)<=64:
            raise ValueError("SSID must contain 1-32 raw octets")
        ssid=bytes.fromhex(self.ssid_hex)
        if ssid.hex()!=self.ssid_hex:raise ValueError("canonical SSID hex required")
        if self.security not in SECURITY:raise ValueError("unsupported security")
        if self.security=="open":
            if self.credential_ref is not None:raise ValueError("open network has no credential reference")
        else:
            ident(self.credential_ref)
        if type(self.priority) is not int or not 0<=self.priority<=100 or type(self.auto_connect) is not bool:
            raise ValueError("invalid selection policy")
        if type(self.endpoints) is not tuple or len(self.endpoints)>MAX_ENDPOINTS:
            raise ValueError("invalid endpoint list")
        keys=set();addresses=set()
        for p in self.endpoints:
            if not isinstance(p,EndpointProfile):raise ValueError("invalid endpoint profile")
            key=(p.mode,p.role)
            if key in keys:raise ValueError("duplicate endpoint")
            keys.add(key)
            if p.ipv4.address is not None:
                a=(p.mode,p.ipv4.address)
                if a in addresses:raise ValueError("duplicate static address")
                addresses.add(a)
    def record(self):
        return {"network_id":self.network_id,"ssid_hex":self.ssid_hex,
                "security":self.security,"credential_ref":self.credential_ref,
                "priority":self.priority,"auto_connect":self.auto_connect,
                "endpoints":[p.record() for p in self.endpoints]}
    def summary(self):
        return {"network_id":self.network_id,"ssid_hex":self.ssid_hex,
                "security":self.security,"priority":self.priority,
                "auto_connect":self.auto_connect,"endpoints":[p.record() for p in self.endpoints]}

@dataclass(frozen=True)
class ProfileStore:
    networks:tuple=()
    preferred:str|None=None
    def __post_init__(self):
        if type(self.networks) is not tuple or len(self.networks)>MAX_NETWORKS:
            raise ValueError("invalid network list")
        ids=set()
        for n in self.networks:
            if not isinstance(n,NetworkProfile) or n.network_id in ids:
                raise ValueError("duplicate or invalid network")
            ids.add(n.network_id)
        if self.preferred is not None:
            ident(self.preferred)
            if self.preferred not in ids:raise ValueError("unknown preferred network")
    def get(self,network_id):
        return next((p for p in self.networks if p.network_id==network_id),None)
    def candidates(self,eligible):
        """Sort already-verified network IDs; SSID alone is not identity."""
        ids=set(eligible)
        return tuple(sorted((n for n in self.networks if n.auto_connect and n.network_id in ids),
                     key=lambda n:(n.network_id!=self.preferred,-n.priority,n.network_id)))
    def install(self,fabric):
        if not isinstance(fabric,Fabric) or fabric.owner is not None or fabric.addresses:
            raise ValueError("install only on a detached reference fabric")
        # Stage in a new dictionary; publish only after all validation.
        staged={}
        for n in self.networks:
            for p in n.endpoints:
                staged.setdefault((n.network_id,p.mode),{})[p.role]=p.ipv4
        fabric.profiles=staged
    def encode(self):
        data=json.dumps({"version":1,"preferred":self.preferred,
                         "networks":[n.record() for n in self.networks]},
                        ensure_ascii=True,sort_keys=True,separators=(",",":")).encode("ascii")
        if len(data)>MAX_BYTES:raise ValueError("profile snapshot too large")
        return data
    @classmethod
    def decode(cls,data):
        if not isinstance(data,bytes) or len(data)>MAX_BYTES:raise ValueError("invalid snapshot size")
        try:
            obj=exact(json.loads(data.decode("utf-8"),object_pairs_hook=unique_object),
                      ("version","preferred","networks"))
            if type(obj["version"]) is not int or obj["version"]!=1:raise ValueError("unknown snapshot version")
            if type(obj["networks"]) is not list or len(obj["networks"])>MAX_NETWORKS:
                raise ValueError("invalid network list")
            networks=[]
            for n in obj["networks"]:
                exact(n,("network_id","ssid_hex","security","credential_ref","priority","auto_connect","endpoints"))
                if type(n["endpoints"]) is not list or len(n["endpoints"])>MAX_ENDPOINTS:
                    raise ValueError("invalid endpoint list")
                eps=[]
                for p in n["endpoints"]:
                    exact(p,("mode","role","address","gateway"))
                    if any(p[k] is not None and not isinstance(p[k],str) for k in ("address","gateway")):
                        raise ValueError("invalid IPv4 representation")
                    eps.append(EndpointProfile(Mode(p["mode"]),p["role"],IPv4Profile(p["address"],p["gateway"])))
                networks.append(NetworkProfile(n["network_id"],n["ssid_hex"],n["security"],
                                n["credential_ref"],n["priority"],n["auto_connect"],tuple(eps)))
            return cls(tuple(networks),obj["preferred"])
        except (TypeError,KeyError,UnicodeError,RecursionError) as exc:
            raise ValueError("invalid profile snapshot") from exc
    @classmethod
    def load(cls,path):
        with Path(path).open("rb") as fp:return cls.decode(fp.read(MAX_BYTES+1))
    def save(self,path):
        """Atomic replace of non-secret metadata. Caller owns the directory."""
        path=Path(path);data=self.encode()
        tmp=None
        try:
            with tempfile.NamedTemporaryFile(mode="wb",dir=path.parent,prefix=".meapi-profile-",delete=False) as fp:
                tmp=Path(fp.name);fp.write(data);fp.flush();os.fsync(fp.fileno())
            os.replace(tmp,path);tmp=None
        finally:
            if tmp is not None:tmp.unlink(missing_ok=True)
