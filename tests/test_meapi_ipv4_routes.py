import sys,unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools/exoboot"))
from meapi_network_model import Fabric,Evidence,IPv4Profile
from meapi_address_leases import AddressLeases
from meapi_ipv4_routes import IPv4Routes,Tuple4,FIRST_PORT,LAST_PORT
def pkt(src="192.0.2.102",dst="203.0.113.8",sport=1234,dport=443,proto="tcp"):
    return Tuple4(proto,src,sport,dst,dport)
class RouteTests(unittest.TestCase):
    def setup(self,mode="nat",capacity=128):
        f=Fabric(b"synthetic-route-id-01")
        e=f.claim("mock")
        e=f.attach("mock",e,"lab",Evidence(True,True,True),"192.0.2.0/24","192.0.2.1",mode)
        f.activate("windows")
        l=AddressLeases(f,"mock",e,pool=["192.0.2.102","192.0.2.103"] if mode=="nat" else [])
        self.grant(l,"windows","192.0.2.102")
        return f,l,IPv4Routes(l,uplink_ip="198.51.100.10" if mode=="nat" else None,capacity=capacity)
    def grant(self,l,role,ip,now=0,seconds=1000):
        return l.accept(l.request(role,now),ip,now,source="local" if l.f.mode.value=="nat" else "upstream",
                        conflict_checked=True,seconds=seconds)
    def test_nat_roundtrip(self):
        f,l,r=self.setup();p=pkt()
        flow=r.outbound("windows",p,0)
        self.assertEqual(str(flow.external.source),"198.51.100.10")
        self.assertEqual(flow.external.sport,FIRST_PORT)
        self.assertEqual(r.inbound(flow.external.reverse(),1),("windows",p.reverse()))
        self.assertEqual(r.outbound("windows",p,2),flow)
    def test_proxy_keeps_address(self):
        f,l,r=self.setup("proxy");p=pkt(dst="192.0.2.55")
        flow=r.outbound("windows",p,0)
        self.assertEqual(flow.original,flow.external)
        self.assertEqual(r.inbound(p.reverse(),0),("windows",p.reverse()))
    def test_no_unsolicited_or_wrong_peer(self):
        f,l,r=self.setup()
        self.assertIsNone(r.inbound(pkt().reverse(),0))
        flow=r.outbound("windows",pkt(),1)
        rev=flow.external.reverse()
        self.assertIsNone(r.inbound(Tuple4("tcp","203.0.113.9",rev.sport,rev.destination,rev.dport),1))
        self.assertIsNone(r.inbound(Tuple4("udp",rev.source,rev.sport,rev.destination,rev.dport),1))
    def test_source_and_management_isolation(self):
        f,l,r=self.setup()
        self.grant(l,"ipmi","192.0.2.103")
        for role,p in (("ipmi",pkt(src="192.0.2.103")),("linux",pkt()),("windows",pkt(src="192.0.2.103")),
                       ("windows",pkt(dst="192.0.2.103")),("windows",pkt(dst="192.0.2.1")),
                       ("windows",pkt(dst="192.0.2.50")),("windows",pkt(dst="198.51.100.10"))):
            self.assertIsNone(r.outbound(role,p,0))
    def test_idle_and_capacity(self):
        f,l,r=self.setup(capacity=1);p=pkt(proto="udp")
        old=r.outbound("windows",p,0)
        self.assertIsNone(r.outbound("windows",pkt(sport=1235),1))
        r.expire(60);self.assertIsNone(r.inbound(old.external.reverse(),60))
        new=r.outbound("windows",p,60);self.assertNotEqual(old.external.sport,new.external.sport)
    def test_guest_switch_flushes(self):
        f,l,r=self.setup();old=r.outbound("windows",pkt(),0)
        f.activate("linux");self.grant(l,"linux","192.0.2.103",1)
        new=r.outbound("linux",pkt(src="192.0.2.103"),1)
        self.assertNotEqual(old.external.sport,new.external.sport)
        self.assertIsNone(r.inbound(old.external.reverse(),1))
        f.activate("windows");self.grant(l,"windows","192.0.2.102",2)
        self.assertIsNone(r.inbound(new.external.reverse(),2))
    def test_reissued_lease_flushes(self):
        f,l,r=self.setup();old=r.outbound("windows",pkt(),0)
        l.release("windows",1);self.grant(l,"windows","192.0.2.102",1)
        self.assertIsNone(r.inbound(old.external.reverse(),1))
    def test_network_change_flushes(self):
        f,l,r=self.setup();old=r.outbound("windows",pkt(),0)
        f.attach("mock",l.epoch,"other",Evidence(upstream=True),"192.0.2.0/24","192.0.2.1","nat")
        self.assertIsNone(r.inbound(old.external.reverse(),1));self.assertFalse(r.flows)
    def test_validation(self):
        f,l,r=self.setup()
        for kw in ({"sport":0},{"dport":True},{"dst":"224.0.0.1"},{"src":"127.0.0.1"},{"proto":"icmp"}):
            with self.assertRaises(ValueError):pkt(**kw)
        with self.assertRaises(ValueError):IPv4Routes(l,uplink_ip="192.0.2.50")
        r.expire(1)
        with self.assertRaises(ValueError):r.expire(0)
    def test_port_exhaustion(self):
        f,l,r=self.setup();r.next_port=LAST_PORT
        self.assertEqual(r.outbound("windows",pkt(),0).external.sport,LAST_PORT)
        self.assertIsNone(r.outbound("windows",pkt(sport=1235),0))
    def test_reserved_inactive_ip(self):
        f,l,r=self.setup("proxy")
        f.set_profile("lab","proxy","linux",IPv4Profile("192.0.2.103"))
        self.assertIsNone(r.outbound("windows",pkt(dst="192.0.2.103"),0))
