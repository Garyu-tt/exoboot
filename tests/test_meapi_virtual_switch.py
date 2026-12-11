import sys,unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools/exoboot"))
from meapi_network_model import Fabric,Evidence
from meapi_virtual_switch import VirtualSwitch,PriorityQueue,BROADCAST,QUEUE_LIMIT,MGMT_BURST
UP=b"\x02\x99\x88\x77\x66\x55"
def frame(dst,src,kind=0x0800,body=b"payload"):
    return dst+src+kind.to_bytes(2,"big")+body

class SwitchTests(unittest.TestCase):
    def setUp(self):
        self.f=Fabric(b"synthetic-switch-id-01")
        self.e=self.f.claim("mock-radio")
        self.f.activate("horizon")
        self.attach("bridge")
        self.s=VirtualSwitch(self.f)
    def attach(self,mode):
        self.e=self.f.attach("mock-radio",self.e,"lab",Evidence(True,True,True),
                             "192.0.2.0/24","192.0.2.1",mode)
    def mac(self,role):return bytes.fromhex(self.f.macs[role].replace(":",""))
    def test_guest_uplink_roundtrip(self):
        g=self.s.token("horizon");u=self.s.token("uplink")
        outbound=frame(UP,self.mac("horizon"))
        inbound=frame(self.mac("horizon"),UP)
        self.assertEqual(self.s.send(g,outbound),("uplink",))
        self.assertEqual(self.s.receive(u),outbound)
        self.assertEqual(self.s.send(u,inbound),("horizon",))
        self.assertEqual(self.s.receive(g),inbound)
    def test_broadcast_not_management(self):
        g=self.s.token("horizon");u=self.s.token("uplink");m=self.s.token("ipmi")
        pkt=frame(BROADCAST,UP,0x0806)
        self.assertEqual(self.s.send(u,pkt),("horizon",))
        self.assertEqual(self.s.receive(g),pkt);self.assertIsNone(self.s.receive(m))
        self.assertEqual(self.s.send(g,frame(BROADCAST,self.mac("horizon"),0x0806)),("uplink",))
    def test_management_isolated(self):
        g=self.s.token("horizon");u=self.s.token("uplink");m=self.s.token("ipmi")
        self.assertEqual(self.s.send(g,frame(self.mac("ipmi"),self.mac("horizon"))),())
        self.assertEqual(self.s.send(u,frame(self.mac("ipmi"),UP)),())
        self.assertEqual(self.s.send(m,frame(UP,self.mac("ipmi"))),())
        self.assertIsNone(self.s.receive(m));self.assertIsNone(self.s.receive(u))
    def test_invalid_packets_and_sources(self):
        g=self.s.token("horizon");u=self.s.token("uplink")
        for bad in (b"",frame(UP,self.mac("ipmi")),frame(UP,self.mac("horizon"),0x8100),
                    frame(UP,self.mac("horizon"),body=b"x"*1501)):
            self.assertEqual(self.s.send(g,bad),())
        self.assertEqual(self.s.send(u,frame(self.mac("horizon"),self.mac("ipmi"))),())
        self.assertEqual(self.s.drops,5)
    def test_queue_bound(self):
        g=self.s.token("horizon");u=self.s.token("uplink")
        pkt=frame(UP,self.mac("horizon"))
        for _ in range(QUEUE_LIMIT):self.assertEqual(self.s.send(g,pkt),("uplink",))
        self.assertEqual(self.s.send(g,pkt),())
        self.assertEqual([self.s.receive(u) for _ in range(QUEUE_LIMIT)],[pkt]*QUEUE_LIMIT)
        self.assertIsNone(self.s.receive(u))
    def test_guest_aba_invalidates_old_ports(self):
        g=self.s.token("horizon");u=self.s.token("uplink")
        self.s.send(g,frame(UP,self.mac("horizon")))
        self.f.activate("windows");self.f.activate("horizon")
        self.assertIsNone(self.s.receive(u))
        self.assertIsNone(self.s.receive(self.s.token("uplink")))
        self.assertEqual(self.s.send(g,frame(UP,self.mac("horizon"))),())
    def test_other_modes_no_raw_bridge(self):
        for mode in ("proxy","nat"):
            self.attach(mode)
            g=self.s.token("horizon")
            with self.assertRaises(ValueError):self.s.token("uplink")
            self.assertEqual(self.s.send(g,frame(UP,self.mac("horizon"))),())
        self.f.release("mock-radio",self.e)
        with self.assertRaises(ValueError):self.s.token("uplink")
    def test_network_change_flushes(self):
        u=self.s.token("uplink");g=self.s.token("horizon")
        self.s.send(u,frame(self.mac("horizon"),UP))
        self.attach("bridge")
        self.assertIsNone(self.s.receive(g))
        self.assertIsNone(self.s.receive(self.s.token("horizon")))
    def test_priority_and_fairness(self):
        q=PriorityQueue();data=frame(UP,self.mac("horizon"));mgmt=frame(UP,self.mac("ipmi"))
        for _ in range(QUEUE_LIMIT):self.assertTrue(q.push(data))
        self.assertFalse(q.push(data))
        for _ in range(MGMT_BURST+1):self.assertTrue(q.push(mgmt,management=True))
        self.assertEqual([q.pop() for _ in range(MGMT_BURST)],[mgmt]*MGMT_BURST)
        self.assertEqual(q.pop(),data);self.assertEqual(q.pop(),mgmt)
