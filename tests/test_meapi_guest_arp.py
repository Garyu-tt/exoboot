import unittest
from ipaddress import IPv4Address
import test_meapi_ethernet_abi as fixture
import test_meapi_neighbor as neighbor
from test_meapi_ethernet_abi import GW,UP,PEER,frame
from meapi_guest_arp import GuestArpPort,REPLY_TTL,ARP_BURST
from meapi_neighbor import ARP,HEADER,BROADCAST
from meapi_network_model import GUESTS
from meapi_ethernet_abi import decode_frame

def ip(v):return IPv4Address(v).packed
def request(mac,source="192.0.2.20",target="192.0.2.1",dst=BROADCAST,tha=bytes(6)):
    return dst+mac+ARP+HEADER+b"\0\1"+mac+ip(source)+tha+ip(target)
def answer(mac,source="192.0.2.20",target="192.0.2.1"):
    return mac+GW+ARP+HEADER+b"\0\2"+GW+ip(target)+mac+ip(source)

class GuestArpTests(unittest.TestCase):
    setup=fixture.AbiTests.setup
    def test_all_roles_modes(self):
        for role in GUESTS:
            for mode in ("nat","proxy"):
                f,e,s,n,a,mac=self.setup(mode,role)
                p=GuestArpPort(a)
                for dst,tha in ((BROADCAST,bytes(6)),(GW,GW)):
                    self.assertTrue(p.send(n,request(mac,dst=dst,tha=tha),0))
                    self.assertEqual(p.receive(n,0),answer(mac))
                    self.assertIsNone(p.receive(n,0))
                self.assertIsNone(a.drain("mock",e,0))
                self.assertFalse(s.transport.routes.flows)

    def test_bridge_transparent(self):
        f,e,s,n,a,mac=self.setup("bridge")
        p=GuestArpPort(a);q=request(mac)
        self.assertTrue(p.send(n,q,0))
        self.assertIsNone(p.receive(n,0))
        self.assertEqual(a.drain("mock",e,0),q)
        self.assertTrue(a.ingest("mock",e,answer(mac),0))
        self.assertEqual(p.receive(n,0),answer(mac))

    def test_reject_wrong_and_unknown(self):
        f,e,s,n,a,mac=self.setup("proxy")
        p=GuestArpPort(a);q=request(mac)
        for cut in range(len(q)):self.assertFalse(p.send(n,q[:cut],0))
        for i in (0,6,12,14,16,18,19,20,22,28,32,38):
            b=bytearray(q);b[i]^=1
            self.assertFalse(p.send(n,bytes(b),0))
        for kwargs in (dict(source="0.0.0.0"),dict(source="192.0.2.21"),
                       dict(target="192.0.2.20"),dict(target="192.0.2.55"),
                       dict(target="203.0.113.8"),dict(dst=PEER),dict(tha=PEER)):
            self.assertFalse(p.send(n,request(mac,**kwargs),0))
        self.assertFalse(p.send(n,answer(mac),0))
        self.assertFalse(p.send(n,q+b"x"*19,0))
        self.assertIsNone(p.receive(n,0))
        self.assertFalse(s.transport.routes.flows)

    def test_queue_coalescing_expiry_and_fairness(self):
        f,e,s,n,a,mac=self.setup("nat")
        p=GuestArpPort(a);q=request(mac)
        for _ in range(30):self.assertTrue(p.send(n,q,0))
        self.assertEqual(len(p.replies),1)
        self.assertTrue(p.send(n,q,REPLY_TTL-1))
        self.assertIsNone(p.receive(n,REPLY_TTL))
        now=REPLY_TTL
        tx=frame(mac,GW,"192.0.2.20","203.0.113.8")
        self.assertTrue(p.send(n,tx,now))
        out=decode_frame(a.drain("mock",e,now),UP,PEER)
        rx=frame(PEER,UP,"203.0.113.8",str(out.endpoint.source),443,out.endpoint.sport)
        self.assertTrue(a.ingest("mock",e,rx,now))
        for _ in range(ARP_BURST):
            self.assertTrue(p.send(n,q,now))
            self.assertEqual(p.receive(n,now),answer(mac))
        self.assertTrue(p.send(n,q,now))
        data=p.receive(n,now)
        self.assertEqual(decode_frame(data,GW,mac).endpoint.dport,1234)
        self.assertEqual(p.receive(n,now),answer(mac))

    def test_lease_generation_and_handoff(self):
        for action in ("expire","reissue","handoff"):
            f,e,s,n,a,mac=self.setup("nat",seconds=2)
            p=GuestArpPort(a)
            self.assertTrue(p.send(n,request(mac),0))
            if action=="reissue":
                s.leases.release("linux",1)
                s.observe_address("mock",e,s.request_address(n,1),"192.0.2.20",1,
                                  source="local",seconds=100,conflict_checked=True)
                self.assertIsNone(p.receive(n,1))
            elif action=="expire":
                self.assertIsNone(p.receive(n,2))
                self.assertFalse(p.send(n,request(mac),2))
            else:
                f.activate("windows");w=s.open("windows",1)
                with self.assertRaises(ValueError):p.receive(n,1)
                self.assertIsNone(p.receive(w,1))
            self.assertFalse(p.replies)

    def test_dynamic_end_to_end(self):
        for mode in ("nat","proxy"):
            f,e,s,n,a,mac,source,router=neighbor.NeighborTests.setup(self,mode)
            p=GuestArpPort(a)
            self.assertTrue(p.send(n,request(mac),0))
            self.assertEqual(p.receive(n,0),answer(mac))
            self.assertTrue(p.send(n,frame(mac,GW,"192.0.2.20","203.0.113.8"),0))
            self.assertIsNone(a.drain("mock",e,0))
            self.assertIsNotNone(a.resolver.request("mock",e,0))
            self.assertTrue(a.resolver.observe("mock",e,neighbor.reply(source,router),0,verified=True))
            out=decode_frame(a.drain("mock",e,0),UP,PEER)
            self.assertTrue(a.ingest("mock",e,frame(PEER,UP,"203.0.113.8",
                            str(out.endpoint.source),443,out.endpoint.sport),1))
            self.assertEqual(decode_frame(p.receive(n,1),GW,mac).endpoint.dport,1234)

if __name__=="__main__":unittest.main()
