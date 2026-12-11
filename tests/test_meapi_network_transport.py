import sys,unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools/exoboot"))
from meapi_network_model import Fabric,Evidence
from meapi_address_leases import AddressLeases
from meapi_ipv4_routes import Tuple4
from meapi_network_transport import NetworkTransport,Packet
from meapi_virtual_switch import QUEUE_LIMIT,MGMT_BURST

class TransportTests(unittest.TestCase):
    def setup(self,mode="nat"):
        f=Fabric(b"synthetic-transport-01")
        e=f.claim("mock")
        e=f.attach("mock",e,"lab",Evidence(True,True,True),"192.0.2.0/24","192.0.2.1",mode)
        f.activate("windows")
        l=AddressLeases(f,"mock",e,pool=["192.0.2.102","192.0.2.103"] if mode=="nat" else [])
        self.grant(l,"windows","192.0.2.102")
        t=NetworkTransport(l,uplink_ip="198.51.100.10" if mode=="nat" else None)
        return f,l,t
    def grant(self,l,role,ip,now=0,seconds=1000):
        return l.accept(l.request(role,now),ip,now,source="local" if l.f.mode.value=="nat" else "upstream",
                        seconds=seconds,conflict_checked=True)
    def packet(self,src="192.0.2.102",sport=1234,proto="tcp"):
        return Packet(Tuple4(proto,src,sport,"203.0.113.8",443),b"synthetic")
    def test_routed_roundtrip(self):
        for mode in ("nat","proxy"):
            f,l,t=self.setup(mode);g=t.token("windows",0);u=t.token("uplink",0)
            p=self.packet()
            self.assertTrue(t.submit(g,p,0))
            out=t.receive(u,0)
            self.assertEqual(out.payload,p.payload)
            self.assertEqual(str(out.endpoint.source),"198.51.100.10" if mode=="nat" else "192.0.2.102")
            self.assertTrue(t.ingest(u,Packet(out.endpoint.reverse(),b"reply"),1))
            self.assertEqual(t.receive(g,1),Packet(p.endpoint.reverse(),b"reply"))
    def test_bridge_roundtrip(self):
        f,l,t=self.setup("bridge");g=t.token("windows",0);u=t.token("uplink",0)
        mac=bytes.fromhex(f.macs["windows"].replace(":",""))
        peer=b"\x02\x11\x22\x33\x44\x55"
        out=peer+mac+b"\x08\x00"+b"test"
        inc=mac+peer+b"\x08\x00"+b"reply"
        self.assertTrue(t.submit(g,out,0));self.assertEqual(t.receive(u,0),out)
        self.assertTrue(t.ingest(u,inc,0));self.assertEqual(t.receive(g,0),inc)
    def test_capacity_before_nat_allocation(self):
        f,l,t=self.setup();g=t.token("windows",0)
        for i in range(QUEUE_LIMIT):self.assertTrue(t.submit(g,self.packet(sport=1000+i),0))
        self.assertFalse(t.submit(g,self.packet(sport=9999),0))
        self.assertEqual(len(t.routes.flows),QUEUE_LIMIT)
        self.assertTrue(t.observe(0))
    def test_guest_aba_flush(self):
        f,l,t=self.setup();g=t.token("windows",0);u=t.token("uplink",0)
        self.assertTrue(t.submit(g,self.packet(),0))
        f.activate("linux");f.activate("windows");self.grant(l,"windows","192.0.2.102",1)
        self.assertIsNone(t.receive(u,1))
        self.assertFalse(t.submit(g,self.packet(),1))
        self.assertEqual(t.flushed,1)
        self.assertTrue(t.submit(t.token("windows",1),self.packet(),1))
    def test_lease_reissue_flushes(self):
        f,l,t=self.setup();g=t.token("windows",0);u=t.token("uplink",0)
        t.submit(g,self.packet(),0)
        l.release("windows",1);self.grant(l,"windows","192.0.2.102",1)
        self.assertIsNone(t.receive(u,1));self.assertFalse(t.submit(g,self.packet(),1))
    def test_flow_timeout_before_dequeue(self):
        f,l,t=self.setup();g=t.token("windows",0);u=t.token("uplink",0)
        t.submit(g,self.packet(proto="udp"),0)
        self.assertIsNone(t.receive(u,60));self.assertEqual(t.dropped,1)
    def test_no_unsolicited_or_management(self):
        f,l,t=self.setup();u=t.token("uplink",0)
        with self.assertRaises(ValueError):t.token("ipmi",0)
        self.assertFalse(t.ingest(u,Packet(self.packet().endpoint.reverse()),0))
        self.assertFalse(t.submit(u,self.packet(),0))
        self.assertFalse(t.submit(t.token("windows",0),self.packet(src="192.0.2.103"),0))
    def test_network_change_closes(self):
        f,l,t=self.setup();u=t.token("uplink",0);g=t.token("windows",0)
        t.submit(g,self.packet(),0)
        f.attach("mock",l.epoch,"new",Evidence(upstream=True),"192.0.2.0/24","192.0.2.1","nat")
        self.assertIsNone(t.receive(u,1));self.assertTrue(t.closed)
        with self.assertRaises(ValueError):t.token("windows",1)
    def test_local_diagnostic_fairness(self):
        f,l,t=self.setup();g=t.token("windows",0);u=t.token("uplink",0)
        for _ in range(QUEUE_LIMIT):self.assertTrue(t.submit(g,self.packet(),0))
        for _ in range(QUEUE_LIMIT):self.assertTrue(t.observe(0))
        self.assertFalse(t.observe(0))
        for _ in range(MGMT_BURST):self.assertEqual(t.next_local_work(0)[0],"diagnostic")
        self.assertEqual(t.next_local_work(0),("data",None))
        self.assertIsNotNone(t.receive(u,0))
        self.assertEqual(t.next_local_work(0)[0],"diagnostic")
    def test_payload_bound(self):
        with self.assertRaises(ValueError):Packet(self.packet().endpoint,b"x"*1461)
        with self.assertRaises(ValueError):Packet(self.packet().endpoint,bytearray())

    def test_bridge_lease_reissue_flush_and_fairness(self):
        f,l,t=self.setup("bridge");g=t.token("windows",0)
        mac=bytes.fromhex(f.macs["windows"].replace(":",""))
        out=b"\x02\x11\x22\x33\x44\x55"+mac+b"\x08\x00"+b"test"
        self.assertTrue(t.submit(g,out,0))
        for _ in range(MGMT_BURST+1):self.assertTrue(t.observe(0))
        for _ in range(MGMT_BURST):self.assertEqual(t.next_local_work(0)[0],"diagnostic")
        self.assertEqual(t.next_local_work(0),("data",None))
        l.release("windows",1)
        with self.assertRaises(ValueError):t.token("uplink",1)
        self.grant(l,"windows","192.0.2.102",1)
        self.assertIsNone(t.receive(t.token("uplink",1),1))
        self.assertFalse(t.submit(g,out,1))
