import sys,unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools/exoboot"))
from meapi_network_model import Fabric,Evidence,IPv4Profile
from meapi_address_leases import AddressLeases

class LeaseTests(unittest.TestCase):
    def setup(self,mode="nat"):
        f=Fabric(b"synthetic-dhcp-id-001")
        e=f.claim("mock")
        e=f.attach("mock",e,"lab",Evidence(True,True,True),"192.0.2.0/24","192.0.2.1",mode)
        f.activate("windows")
        pool=["192.0.2.100","192.0.2.101","192.0.2.102"] if mode=="nat" else []
        return f,AddressLeases(f,"mock",e,pool=pool)
    def grant(self,l,role,now=0,seconds=60):
        q=l.request(role,now)
        return l.accept(q,l.candidate(q,now),now,source="local",conflict_checked=True,seconds=seconds)
    def test_individual_leases_and_expiry(self):
        f,l=self.setup()
        a=self.grant(l,"ipmi");b=self.grant(l,"windows",seconds=30)
        self.assertNotEqual(a.address,b.address)
        l.expire(30);self.assertNotIn("windows",f.addresses);self.assertIn("ipmi",f.addresses)
        self.assertEqual(l.snapshot(60),());self.assertFalse(f.addresses)
    def test_switch_os_keeps_ipmi_and_reserves_inactive(self):
        f,l=self.setup()
        a=self.grant(l,"ipmi");b=self.grant(l,"windows")
        old=l.request("windows",1)
        f.activate("linux")
        c=self.grant(l,"linux",2)
        self.assertNotEqual(b.address,c.address)
        self.assertEqual(f.addresses["ipmi"],a.address)
        f.activate("windows")
        with self.assertRaises(ValueError):
            l.accept(old,b.address,3,source="local",conflict_checked=True,seconds=60)
        self.assertEqual(self.grant(l,"windows",3).address,b.address)
    def test_upstream_only(self):
        for mode in ("proxy","bridge"):
            f,l=self.setup(mode);q=l.request("windows",0)
            with self.assertRaises(ValueError):l.candidate(q,0)
            with self.assertRaises(ValueError):l.accept(q,"192.0.2.100",0,source="local",seconds=60,conflict_checked=True)
            a=l.accept(q,"192.0.2.110",0,source="upstream",seconds=60,conflict_checked=True)
            self.assertEqual(str(a.address),"192.0.2.110")
            with self.assertRaises(ValueError):AddressLeases(f,"mock",l.epoch,pool=["192.0.2.120"])
    def test_static_reservation(self):
        f,l=self.setup()
        f.set_profile("lab","nat","ipmi",IPv4Profile("192.0.2.100","192.0.2.1"))
        b=self.grant(l,"windows");self.assertEqual(str(b.address),"192.0.2.101")
        q=l.request("ipmi",0)
        a=l.accept(q,l.candidate(q,0),0,source="static",conflict_checked=True)
        self.assertIsNone(a.expires)
        l.expire(100);self.assertEqual(f.addresses["ipmi"],a.address)
    def test_conflict_and_bad_lifetime(self):
        f,l=self.setup();a=self.grant(l,"ipmi")
        q=l.request("windows",0)
        for secs in (0,-1,True,86401):
            with self.assertRaises(ValueError):l.accept(q,"192.0.2.101",0,source="local",seconds=secs,conflict_checked=True)
        with self.assertRaises(ValueError):l.accept(q,a.address,0,source="local",seconds=60,conflict_checked=True)
        with self.assertRaises(ValueError):l.accept(q,"192.0.2.101",0,source="local",seconds=60)
        self.assertNotIn("windows",f.addresses)
    def test_stale_and_replay(self):
        f,l=self.setup();q=l.request("windows",0);q2=l.request("windows",0)
        with self.assertRaises(ValueError):l.candidate(q,0)
        l.accept(q2,"192.0.2.100",0,source="local",seconds=60,conflict_checked=True)
        with self.assertRaises(ValueError):l.candidate(q2,0)
        f.attach("mock",l.epoch,"other",Evidence(upstream=True),"198.51.100.0/24","198.51.100.1","nat")
        with self.assertRaises(RuntimeError):l.snapshot(1)
    def test_clock_and_release(self):
        f,l=self.setup();self.grant(l,"ipmi",10)
        with self.assertRaises(ValueError):l.expire(9)
        l.release("ipmi",11);self.assertFalse(f.addresses)
        self.assertEqual(l.snapshot(11),())
    def test_pool_exhaustion(self):
        f,l=self.setup()
        self.grant(l,"ipmi");self.grant(l,"windows")
        f.activate("linux");self.grant(l,"linux")
        f.activate("horizon")
        self.assertIsNone(l.candidate(l.request("horizon",1),1))
    def test_profile_change_invalidates_old_lease(self):
        f,l=self.setup();self.grant(l,"ipmi")
        f.set_profile("lab","nat","ipmi",IPv4Profile("192.0.2.102"))
        self.assertEqual(l.snapshot(1),())
        self.assertNotIn("ipmi",f.addresses)

    def test_new_static_reservation_revokes_conflicting_dynamic_lease(self):
        f,l=self.setup();a=self.grant(l,"windows")
        f.set_profile("lab","nat","ipmi",IPv4Profile(str(a.address)))
        self.assertEqual(l.snapshot(1),())
        self.assertNotIn("windows",f.addresses)
        q=l.request("ipmi",1)
        self.assertEqual(l.accept(q,a.address,1,source="static",conflict_checked=True).address,a.address)
