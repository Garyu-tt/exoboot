"""Virtual WLAN control-plane reference. No live association or remote control.

A trusted local supervisor provides scan results and observed link state.
Guest requests produce inert intents, never invoke a radio or secret provider.
Serialize calls externally; tokens are lifecycle IDs, not authentication.
"""
from dataclasses import dataclass
from meapi_network_profiles import ProfileStore
from meapi_wlan_linux import AccessPoint,MAC,MAX_APS

SCAN_TTL=30
INTENT_TTL=20

@dataclass(frozen=True)
class Client:
    role:str
    generation:int

@dataclass(frozen=True)
class Intent:
    serial:int
    generation:int
    scan_revision:int
    network_id:str
    bssid:str
    expires:int

class VirtualWlan:
    def __init__(self,fabric,store):
        if not isinstance(store,ProfileStore):raise ValueError("profile store required")
        self.f=fabric;self.store=store
        self.signature=None;self.generation=0;self.scan_revision=0
        self.aps=();self.verified={};self.scan_at=None
        self.link=None;self.pending=None;self.serial=0;self.now=0
        self._sync(0)
    def _sync(self,now):
        if type(now) is not int or now<self.now:raise ValueError("nonmonotonic clock")
        self.now=now
        sig=(self.f.owner,self.f.epoch,self.f.topology_revision)
        if sig!=self.signature:
            # Guest handoff keeps observations, physical owner/epoch change does not.
            if self.signature is None or self.signature[:2]!=sig[:2]:
                self.aps=();self.verified={};self.scan_at=None;self.link=None
                self.scan_revision+=1
            self.signature=sig;self.generation+=1;self.pending=None
        if self.pending and now>=self.pending.expires:self.pending=None
    def _owner(self,owner,epoch,now):
        self._sync(now);self.f._check(owner,epoch)
    def client(self,role,now):
        self._sync(now)
        expected=self.f.guest or "exoboot"
        if role!=expected or self.f.owner is None:raise ValueError("inactive client")
        return Client(role,self.generation)
    def _client(self,client,now):
        self._sync(now)
        if not isinstance(client,Client) or client.role!=(self.f.guest or "exoboot") or client.generation!=self.generation or self.f.owner is None:
            raise ValueError("stale client")
    def publish_scan(self,owner,epoch,aps,verified,now):
        """Trusted backend supplies verified identity bindings, not SSID guesses."""
        self._owner(owner,epoch,now)
        if type(aps) is not tuple or len(aps)>MAX_APS or type(verified) is not dict:
            raise ValueError("invalid scan snapshot")
        seen=set()
        for a in aps:
            if (not isinstance(a,AccessPoint) or not isinstance(a.bssid,str)
                or not MAC.fullmatch(a.bssid) or a.bssid!=a.bssid.lower()
                or a.bssid in seen or not isinstance(a.ssid,str)
                or len(a.ssid.encode("utf-8"))>128
                or type(a.frequency_mhz) is not int or not 2300<=a.frequency_mhz<=7125
                or type(a.signal_percent) is not int or not 0<=a.signal_percent<=100
                or not isinstance(a.security,str) or len(a.security)>128
                or type(a.active) is not bool):
                raise ValueError("invalid access point")
            seen.add(a.bssid)
        if sum(a.active for a in aps)>1:raise ValueError("ambiguous association")
        for bssid,nid in verified.items():
            if bssid not in seen or not isinstance(nid,str) or self.store.get(nid) is None:
                raise ValueError("invalid identity binding")
        self.aps=aps;self.verified=dict(verified);self.scan_at=now
        self.scan_revision+=1;self.pending=None
        # Do not retain a contradictory last-known association.
        if self.link and not any(a.active and (self.verified.get(a.bssid),a.bssid)==self.link for a in aps):
            self.link=None
    def scan(self,client,now):
        self._client(client,now)
        if self.scan_at is None or now-self.scan_at>=SCAN_TTL:return ()
        return tuple({"ssid":a.ssid,"bssid":a.bssid,"frequency_mhz":a.frequency_mhz,
                      "signal_percent":a.signal_percent,"security":a.security,
                      "network_id":self.verified.get(a.bssid)} for a in self.aps)
    def profiles(self,client,now):
        self._client(client,now)
        return tuple(n.summary() for n in self.store.networks)
    def request(self,client,network_id,bssid,now):
        self._client(client,now)
        if self.pending is not None:raise ValueError("intent already pending")
        if self.scan_at is None or now-self.scan_at>=SCAN_TTL:
            raise ValueError("fresh scan required")
        if not isinstance(network_id,str) or not isinstance(bssid,str) or self.verified.get(bssid)!=network_id:
            raise ValueError("unverified network selection")
        self.serial+=1
        self.pending=Intent(self.serial,self.generation,self.scan_revision,network_id,bssid,now+INTENT_TTL)
        return self.pending
    def cancel(self,client,now):
        self._client(client,now);self.pending=None
    def review(self,owner,epoch,intent,now,*,approved=False):
        """Consume a local decision; returns metadata only, no execution."""
        self._owner(owner,epoch,now)
        if not isinstance(intent,Intent) or intent is not self.pending:
            raise ValueError("stale intent")
        self.pending=None
        if approved is not True:return None
        if self.scan_at is None or now-self.scan_at>=SCAN_TTL:return None
        return {"network_id":intent.network_id,"bssid":intent.bssid,
                "operation":"association-proposal","executed":False}
    def observe_link(self,owner,epoch,network_id,bssid,now):
        """Separate backend observation; approval alone is never connected."""
        self._owner(owner,epoch,now)
        if network_id is None and bssid is None:self.link=None;return
        if (not isinstance(network_id,str) or not isinstance(bssid,str)
            or self.scan_at is None or now-self.scan_at>=SCAN_TTL
            or self.verified.get(bssid)!=network_id):
            raise ValueError("unverified link observation")
        if not any(a.bssid==bssid and a.active for a in self.aps):
            raise ValueError("association not observed")
        self.link=(network_id,bssid)
    def status(self,client,now):
        self._client(client,now)
        return {"associated":self.link is not None,
                "network_id":self.link[0] if self.link else None,
                "bssid":self.link[1] if self.link else None,
                "observation_stale":self.scan_at is None or now-self.scan_at>=SCAN_TTL,
                "pending":self.pending is not None,
                "generation":self.generation}
