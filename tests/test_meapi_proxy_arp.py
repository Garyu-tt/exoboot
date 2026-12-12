import sys,unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools/exoboot"))
from meapi_network_model import Fabric,Evidence,IPv4Profile
from meapi_address_leases import AddressLeases
from meapi_proxy_arp import ProxyArp
MAC=b"\x02\x12\x34\x56\x78\x90"
class ProxyTests(unittest.TestCase):
    def setup(self,mode="proxy"):
        f=Fabric(b"synthetic-proxy-id-001")
        e=f.claim("mock")
        e=f.attach("mock",e,"lab",Evidence(True,True,True),"192.0.2.0/24","192.0.2.1",mode)
        f.activate("windows")
        l=AddressLeases(f,"mock",e)
        return f,l,ProxyArp(l,MAC)
    def grant(self,l,role,ip,now=0,seconds=60):
        q=l.request(role,now)
        return l.accept(q,ip,now,source="upstream",seconds=seconds,conflict_checked=True)
    def test_assigned_guest_only(self):
        f,l,p=self.setup()
        self.grant(l,"windows","192.0.2.102")
        self.grant(l,"ipmi","192.0.2.100")
        b=p.decision("192.0.2.1","192.0.2.102",0)
        self.assertEqual(b.role,"windows");self.assertEqual(b.uplink_mac,MAC)
        self.assertTrue(p.current(b,0))
        for ip in ("192.0.2.100","192.0.2.1","192.0.2.103","192.0.2.255","198.51.100.5"):
            self.assertIsNone(p.lookup(ip,0))
    def test_guest_change_and_aba(self):
        f,l,p=self.setup()
        self.grant(l,"windows","192.0.2.102")
        b=p.lookup("192.0.2.102",0)
        f.activate("linux")
        self.assertIsNone(p.lookup("192.0.2.102",1))
        self.grant(l,"linux","192.0.2.103",1)
        self.assertEqual(p.lookup("192.0.2.103",1).role,"linux")
        f.activate("windows")
        self.assertIsNone(p.lookup("192.0.2.102",2))
        self.grant(l,"windows","192.0.2.102",2)
        self.assertFalse(p.current(b,2))
    def test_expiry_and_release(self):
        f,l,p=self.setup()
        self.grant(l,"windows","192.0.2.102",seconds=10)
        b=p.lookup("192.0.2.102",9)
        self.assertFalse(p.current(b,10))
        self.grant(l,"windows","192.0.2.102",11)
        l.release("windows",12)
        self.assertIsNone(p.lookup("192.0.2.102",12))
    def test_static_and_conflict(self):
        f,l,p=self.setup()
        f.set_profile("lab","proxy","windows",IPv4Profile("192.0.2.102"))
        self.assertIsNone(p.lookup("192.0.2.102",0))
        q=l.request("windows",0)
        l.accept(q,"192.0.2.102",0,source="static",conflict_checked=True)
        self.assertIsNotNone(p.lookup("192.0.2.102",0))
        f.set_profile("lab","proxy","windows",IPv4Profile("192.0.2.103"))
        self.assertIsNone(p.lookup("192.0.2.102",1))
        self.assertIsNone(p.lookup("192.0.2.103",1))
    def test_not_proxy_mode(self):
        f,l,p=self.setup("bridge")
        self.grant(l,"windows","192.0.2.102")
        self.assertIsNone(p.lookup("192.0.2.102",0))
    def test_network_generation(self):
        f,l,p=self.setup()
        self.grant(l,"windows","192.0.2.102")
        b=p.lookup("192.0.2.102",0)
        f.attach("mock",l.epoch,"new",Evidence(True,True,True),"192.0.2.0/24","192.0.2.1","proxy")
        self.assertFalse(p.current(b,1))
    def test_sender_validation(self):
        f,l,p=self.setup()
        self.grant(l,"windows","192.0.2.102")
        self.grant(l,"ipmi","192.0.2.100")
        for src in ("0.0.0.0","192.0.2.0","192.0.2.255","192.0.2.102","192.0.2.100","198.51.100.1"):
            self.assertIsNone(p.decision(src,"192.0.2.102",0))
        self.assertIsNotNone(p.decision("192.0.2.50","192.0.2.102",0))
    def test_invalid_mac(self):
        f,l,p=self.setup()
        for bad in (None,b"",bytes(6),b"\xff"*6,b"\x01"+bytes(5),bytes.fromhex(f.macs["windows"].replace(":",""))):
            with self.assertRaises(ValueError):ProxyArp(l,bad)
    def test_no_lease_no_claim(self):
        f,l,p=self.setup()
        f.assign("mock",l.epoch,"windows","192.0.2.102",conflict_checked=True)
        self.assertIsNone(p.lookup("192.0.2.102",0))

    def test_reissued_lease_invalidates_old_binding(self):
        f,l,p=self.setup()
        self.grant(l,"windows","192.0.2.102")
        b=p.lookup("192.0.2.102",0)
        l.release("windows",0)
        self.grant(l,"windows","192.0.2.102")
        self.assertFalse(p.current(b,0))
        self.assertIsNotNone(p.lookup("192.0.2.102",0))
