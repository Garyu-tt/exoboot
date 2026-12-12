"""Guest-side gateway ARP over the offline Ethernet ABI.

Answer only for the configured virtual gateway in routed modes.
Bridge delegates to the existing L2 model. No arbitrary proxy claims,
address learning, actual network operations or guest device driver.
The caller serializes access and owns the underlying ABI exclusively.
"""
from collections import deque
from ipaddress import IPv4Address
from meapi_ethernet_abi import EthernetABI
from meapi_neighbor import ARP,HEADER,BROADCAST
from meapi_network_model import Mode

REPLY_LIMIT=8
REPLY_TTL=5
ARP_BURST=4

class GuestArpPort:
    def __init__(self,abi):
        if not isinstance(abi,EthernetABI):raise ValueError("Ethernet ABI required")
        self.abi=abi
        self.s=abi.s
        self.signature=None
        self.replies=deque()
        self.burst=0

    def _sync(self,nic,now):
        try:status=self.s.status(nic,now)
        except ValueError:
            if self.s.handle is not nic and self.signature and self.signature[0] is not self.s.handle:
                self.replies.clear();self.signature=None;self.burst=0
            raise
        lease=self.s.leases.leases.get(nic.role)
        sig=(nic,self.s.f.epoch,lease.serial if status["data_ready"] else None)
        if sig!=self.signature:
            self.replies.clear();self.burst=0;self.signature=sig
        while self.replies and now>=self.replies[0][0]:
            self.replies.popleft()
        return status

    def send(self,nic,frame,now):
        status=self._sync(nic,now)
        if not status["data_ready"]:return False
        if not isinstance(frame,bytes):return False
        if self.abi.mode==Mode.BRIDGE or frame[12:14]!=ARP:
            return self.abi.send(nic,frame,now)
        if self.abi.mode not in (Mode.NAT,Mode.PROXY):return False
        mac=bytes.fromhex(nic.mac.replace(":",""))
        gateway=self.abi.gateway
        address=IPv4Address(status["address"]).packed
        router=IPv4Address(status["gateway"]).packed
        # Strict Ethernet/IPv4 ARP request, from this guest's live lease.
        # Broadcast or unicast renewal of the known virtual gateway only.
        if (not 42<=len(frame)<=60 or frame[:6] not in (BROADCAST,gateway)
            or frame[6:12]!=mac or frame[12:22]!=ARP+HEADER+b"\0\1"
            or frame[22:28]!=mac or frame[28:32]!=address
            or frame[32:38] not in (bytes(6),gateway) or frame[38:42]!=router):
            return False
        # Coalesce identical queries without extending an old reply's TTL.
        answer=mac+gateway+ARP+HEADER+b"\0\2"+gateway+router+mac+address
        if any(item[1]==answer for item in self.replies):return True
        if len(self.replies)>=REPLY_LIMIT:return False
        self.replies.append((now+REPLY_TTL,answer))
        return True

    def receive(self,nic,now):
        status=self._sync(nic,now)
        if not status["data_ready"]:return None
        if self.replies and self.burst<ARP_BURST:
            self.burst+=1
            return self.replies.popleft()[1]
        frame=self.abi.receive(nic,now)
        self.burst=0
        if frame is not None:return frame
        if self.replies:
            self.burst=1
            return self.replies.popleft()[1]
        return None
