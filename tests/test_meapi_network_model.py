import sys,unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools/exoboot"))
from meapi_network_model import Fabric,Evidence,Mode,IPv4Profile,select_mode,ROLES

class NetworkModelTests(unittest.TestCase):
    def setUp(self):
        self.f=Fabric(b"synthetic-device-id-01");self.e=self.f.claim("mock-radio")
    def attach(self,mode="auto",net="home",subnet="192.168.1.0/24",router="192.168.1.1"):
        self.e=self.f.attach("mock-radio",self.e,net,Evidence(proxy_validated=True,upstream=True),subnet,router,mode)
    def assign(self,role,address):
        self.f.assign("mock-radio",self.e,role,address,conflict_checked=True)
    def test_mode_negotiation(self):
        self.assertEqual(select_mode(Evidence()),Mode.ISOLATED)
        self.assertEqual(select_mode(Evidence(upstream=True)),Mode.NAT)
        self.assertEqual(select_mode(Evidence(proxy_validated=True,upstream=True)),Mode.PROXY)
        self.assertEqual(select_mode(Evidence(True,True,True)),Mode.BRIDGE)
        with self.assertRaises(ValueError):select_mode(Evidence(upstream=True),"bridge")
    def test_stable_virtual_mac(self):
        self.assertEqual(self.f.macs,Fabric(b"synthetic-device-id-01").macs)
        self.assertEqual(len(set(self.f.macs.values())),4)
        for mac in self.f.macs.values():self.assertEqual(int(mac[:2],16)&3,2)
    def test_one_physical_owner(self):
        with self.assertRaises(RuntimeError):self.f.claim("other")
        self.f.release("mock-radio",self.e)
        with self.assertRaises(RuntimeError):self.f.attach("mock-radio",self.e,"home",Evidence())
        new=self.f.claim("other");self.assertGreater(new,self.e)
    def test_guest_switch_keeps_ipmi(self):
        self.attach();self.f.activate("horizon")
        self.assign("ipmi","192.168.1.100");self.assign("horizon","192.168.1.101")
        self.f.activate("windows");self.assign("windows","192.168.1.102")
        self.assertEqual(str(self.f.addresses["ipmi"]),"192.168.1.100")
        self.assertNotIn("horizon",self.f.addresses)
        self.f.activate(None);self.assertEqual(self.f.active_roles,("ipmi",))
        self.assertEqual(len(self.f.addresses),1)
    def test_independent_profiles_and_network_switch(self):
        self.f.set_profile("home","proxy","ipmi",IPv4Profile("192.168.1.100","192.168.1.1"))
        self.f.set_profile("home","proxy","windows",IPv4Profile("192.168.1.102","192.168.1.1"))
        self.attach();self.f.activate("windows")
        self.assign("ipmi","192.168.1.100");self.assign("windows","192.168.1.102")
        self.attach(net="office",subnet="10.0.0.0/24",router="10.0.0.1")
        self.assertFalse(self.f.addresses);self.assertIsNone(self.f.profile("ipmi").address)
        self.assign("ipmi","10.0.0.50")
        self.attach();self.assertEqual(self.f.profile("ipmi").address,"192.168.1.100")
    def test_address_conflicts(self):
        self.attach();self.f.activate("windows")
        self.f.set_profile("home","proxy","linux",IPv4Profile("192.168.1.103"))
        self.assign("ipmi","192.168.1.100")
        for bad in ("192.168.1.0","192.168.1.255","192.168.1.1","192.168.2.2","192.168.1.100","192.168.1.103"):
            with self.subTest(bad=bad),self.assertRaises(ValueError):self.assign("windows",bad)
        with self.assertRaises(ValueError):self.f.assign("mock-radio",self.e,"windows","192.168.1.102")
        with self.assertRaises(ValueError):self.f.set_profile("home","proxy","horizon",IPv4Profile("192.168.1.103"))
    def test_no_stale_lease_after_attach(self):
        self.attach();old=self.e;self.attach()
        with self.assertRaises(RuntimeError):self.f.assign("mock-radio",old,"ipmi","192.168.1.100",conflict_checked=True)
    def test_nat_profiles_are_separate(self):
        self.f.set_profile("home","proxy","ipmi",IPv4Profile("192.168.1.100"))
        self.attach(mode="nat",subnet="10.50.0.0/24",router="10.50.0.1")
        self.assertIsNone(self.f.profile("ipmi").address)
        self.assign("ipmi","10.50.0.100")
