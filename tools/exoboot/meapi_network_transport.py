"""In-memory transport integration for R64 models. No real network I/O.

Trusted single-threaded supervisor calls this module. Tokens are lifecycle
identifiers, not authentication. Telemetry is local only, never WLAN/IPMI.
"""
from collections import deque
from dataclasses import dataclass
from meapi_network_model import Mode
from meapi_ipv4_routes import IPv4Routes,Tuple4
from meapi_virtual_switch import VirtualSwitch,QUEUE_LIMIT,MGMT_BURST

MAX_PAYLOAD=1460

@dataclass(frozen=True)
class Packet:
    endpoint:Tuple4
    payload:bytes=b""
    def __post_init__(self):
        if not isinstance(self.endpoint,Tuple4) or not isinstance(self.payload,bytes) or len(self.payload)>MAX_PAYLOAD:
            raise ValueError("invalid synthetic packet")

@dataclass(frozen=True)
class Envelope:
    role:str
    packet:Packet
    flow:object
    inbound:bool

@dataclass(frozen=True)
class Endpoint:
    role:str
    generation:int

class NetworkTransport:
    def __init__(self,leases,*,uplink_ip=None):
        self.leases=leases;self.f=leases.f;self.epoch=leases.epoch
        self.f._check(leases.owner,self.epoch)
        self.switch=VirtualSwitch(self.f)
        self.routes=IPv4Routes(leases,uplink_ip=uplink_ip) if self.f.mode in (Mode.PROXY,Mode.NAT) else None
        if self.routes is None and uplink_ip is not None:raise ValueError("unexpected NAT address")
        self.generation=0;self.signature=None
        self.tx=deque();self.rx=deque();self.telemetry=deque()
        self.burst=0;self.dropped=0;self.flushed=0
        self.now=0;self.closed=False
    def _sync(self,now):
        if type(now) is not int or now<self.now:raise ValueError("nonmonotonic clock")
        self.now=now
        if self.f.epoch!=self.epoch or self.f.owner!=self.leases.owner:
            self.closed=True
        leases=() if self.closed else self.leases.snapshot(now)
        # Include live lease serial, not just IP, so identical reissue is
        # a different packet generation. Ignore inactive reservations.
        live=tuple((l.role,l.address,l.serial) for l in leases
                   if l.role!="ipmi" and l.role in self.f.active_roles
                   and self.f.addresses.get(l.role)==l.address)
        sig=(self.closed,self.f.topology_revision,live)
        if sig!=self.signature:
            self.flushed+=len(self.tx)+len(self.rx)
            self.tx.clear();self.rx.clear();self.telemetry.clear()
            self.burst=0;self.generation+=1;self.signature=sig
            # Bridge queues belong to the same transport generation as routed queues.
            self.switch=VirtualSwitch(self.f)
        if self.routes:self.routes.expire(now)
        self.switch.sync()
        return live
    def token(self,role,now):
        live=self._sync(now)
        if self.closed or role=="ipmi" or not (role=="uplink" or role==self.f.guest):
            raise ValueError("inactive transport endpoint")
        if self.f.mode==Mode.ISOLATED:raise ValueError("isolated mode")
        if not live:raise ValueError("no live guest lease")
        return Endpoint(role,self.generation)
    def _valid(self,token,role):
        return not self.closed and isinstance(token,Endpoint) and token.role==role and token.generation==self.generation
    def _drop(self):
        self.dropped+=1;return False
    def submit(self,token,packet,now):
        self._sync(now)
        if self.f.guest is None or not self._valid(token,self.f.guest):return self._drop()
        if self.f.mode==Mode.BRIDGE:
            if not isinstance(packet,bytes):return self._drop()
            ok=bool(self.switch.send(self.switch.token(token.role),packet))
            return ok if ok else self._drop()
        if not self.routes or not isinstance(packet,Packet) or len(self.tx)>=QUEUE_LIMIT:return self._drop()
        flow=self.routes.outbound(token.role,packet.endpoint,now)
        if flow is None:return self._drop()
        self.tx.append(Envelope(token.role,Packet(flow.external,packet.payload),flow,False))
        return True
    def ingest(self,token,packet,now):
        self._sync(now)
        if not self._valid(token,"uplink") or self.f.guest is None:return self._drop()
        if self.f.mode==Mode.BRIDGE:
            if not isinstance(packet,bytes):return self._drop()
            ok=bool(self.switch.send(self.switch.token("uplink"),packet))
            return ok if ok else self._drop()
        if not self.routes or not isinstance(packet,Packet) or len(self.rx)>=QUEUE_LIMIT:return self._drop()
        result=self.routes.inbound(packet.endpoint,now)
        if result is None:return self._drop()
        role,original=result
        flow=next((f for f,_ in self.routes.flows.values() if f.role==role and f.external.reverse()==packet.endpoint),None)
        if flow is None:return self._drop()
        self.rx.append(Envelope(role,Packet(original,packet.payload),flow,True))
        return True
    def _pop(self,q):
        while q:
            item=q.popleft()
            current=self.routes.flows.get((item.role,item.flow.original))
            if current is not None and current[0] is item.flow:return item.packet
            self.dropped+=1
        return None
    def receive(self,token,now):
        self._sync(now)
        if not isinstance(token,Endpoint) or token.role not in ("uplink",self.f.guest) or not self._valid(token,token.role):
            return None
        if self.f.mode==Mode.BRIDGE:
            return self.switch.receive(self.switch.token(token.role))
        if self.routes:return self._pop(self.tx if token.role=="uplink" else self.rx)
        return None
    def observe(self,now):
        """Local fixed-shape diagnostic sample; no command or arbitrary input."""
        self._sync(now)
        if self.closed or len(self.telemetry)>=QUEUE_LIMIT:return False
        self.telemetry.append((self.generation,self.f.mode.value,len(self.tx),len(self.rx),self.dropped))
        return True
    def next_local_work(self,now):
        """Model bounded priority of local diagnostics versus data work.

        Return a work-class notification only; never transmits a packet.
        """
        self._sync(now)
        data=bool(self.tx or self.rx)
        if self.f.mode==Mode.BRIDGE and not self.closed:
            data=bool(self.switch._uplink.data or any(self.switch._queues.values()))
        if self.telemetry and (not data or self.burst<MGMT_BURST):
            self.burst=min(self.burst+1,MGMT_BURST)
            return ("diagnostic",self.telemetry.popleft())
        if data:
            self.burst=0
            return ("data",None)
        return None
