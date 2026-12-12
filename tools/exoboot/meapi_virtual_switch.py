"""Bounded, in-memory Ethernet forwarding model. No physical I/O.

The supervisor serializes calls. Port labels are trusted transport identities,
not packet fields. This is not a firewall or an actual network driver.
"""
from collections import deque
from dataclasses import dataclass
from meapi_network_model import ROLES,Mode

UPLINK="uplink"
BROADCAST=b"\xff"*6
ALLOWED_TYPES={0x0800,0x0806,0x86dd}
MAX_FRAME=1514
QUEUE_LIMIT=16
MGMT_BURST=4

@dataclass(frozen=True)
class PortToken:
    role:str
    generation:int

class PriorityQueue:
    """Trusted producer classes, separate capacity and bounded priority burst."""
    def __init__(self):
        self.management=deque();self.data=deque();self.burst=0
    def push(self,frame,*,management=False):
        if type(management) is not bool or not isinstance(frame,bytes) or not 14<=len(frame)<=MAX_FRAME:
            raise ValueError("invalid queue entry")
        q=self.management if management else self.data
        if len(q)>=QUEUE_LIMIT:return False
        q.append(frame);return True
    def pop(self):
        if self.management and (not self.data or self.burst<MGMT_BURST):
            self.burst=min(MGMT_BURST,self.burst+1)
            return self.management.popleft()
        if self.data:
            self.burst=0
            return self.data.popleft()
        return None

class VirtualSwitch:
    def __init__(self,fabric):
        self.fabric=fabric
        self.generation=0
        self._signature=None
        self._ports={}
        self._queues={}
        self.drops=0
        self.sync()

    def sync(self):
        f=self.fabric
        # Distinguish guest A->B->A even if no packet traversed in between.
        sig=(f.epoch,f.topology_revision,f.owner,f.mode,f.active_roles)
        if sig==self._signature:return
        self._signature=sig;self.generation+=1
        self._ports={k:bytes.fromhex(f.macs[k].replace(":","")) for k in f.active_roles}
        if f.owner is not None and f.mode==Mode.BRIDGE:self._ports[UPLINK]=None
        self._queues={k:deque() for k in self._ports}
        self._uplink=PriorityQueue()

    def token(self,role):
        self.sync()
        if role not in self._ports:raise ValueError("inactive port")
        return PortToken(role,self.generation)

    def _valid(self,token):
        return isinstance(token,PortToken) and token.generation==self.generation and token.role in self._ports

    def _drop(self):
        self.drops+=1
        return ()

    def _enqueue(self,source,target,frame):
        if target==UPLINK:
            if self._uplink.push(frame):return True
            self.drops+=1;return False
        q=self._queues[target]
        if len(q)>=QUEUE_LIMIT:
            self.drops+=1;return False
        q.append(frame);return True

    def send(self,token,frame):
        self.sync()
        if not self._valid(token):return self._drop()
        if not isinstance(frame,bytes) or not 14<=len(frame)<=MAX_FRAME:return self._drop()
        dst,src=frame[:6],frame[6:12]
        if (src[0]&1 or src==bytes(6) or dst==bytes(6)
                or int.from_bytes(frame[12:14],"big") not in ALLOWED_TYPES):
            return self._drop()
        role=token.role
        if role==UPLINK:
            if src in self._ports.values():return self._drop()
            # Management port is never accessible from untrusted uplink
            # or guest via this switch. A dedicated authenticated service
            # boundary is required for incoming IPMI traffic.
            targets=[k for k,mac in self._ports.items()
                     if k not in (UPLINK,"ipmi") and (dst==mac or dst==BROADCAST)]
        else:
            if src!=self._ports[role]:return self._drop()
            if dst==self._ports[role]:return self._drop()
            # No guest->IPMI or IPMI->guest L2 path, including broadcasts.
            local=[k for k,mac in self._ports.items() if k!=UPLINK and dst==mac]
            if local:return self._drop()
            if role=="ipmi":
                # Management TX requires a separately qualified egress
                # policy. Reference switch deliberately never enables it.
                return self._drop()
            targets=[UPLINK] if UPLINK in self._ports else []
        if not targets:return self._drop()
        return tuple(k for k in targets if self._enqueue(role,k,frame))

    def receive(self,token):
        self.sync()
        if not self._valid(token):return None
        if token.role==UPLINK:return self._uplink.pop()
        q=self._queues[token.role]
        return q.popleft() if q else None
