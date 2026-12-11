import sys,unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools/exoboot"))
from meapi_network_model import Fabric,Evidence,GUESTS
from meapi_address_leases import AddressLeases
from meapi_guest_nic import GuestNICService
from meapi_dhcp_routed import RoutedDhcp,Offer
from test_meapi_dhcp_bootstrap import packet,DISCOVER,REQUEST

class RoutedTests(unittest.TestCase):
    def setup(self,mode="nat",role="linux"):
        f=Fabric(b"synthetic-routed-dhcp")
        e=f.claim("mock")
        e=f.attach("mock",e,"lab",Evidence(True,True,True),"192.0.2.0/24","192.0.2.1",mode)
        f.activate(role)
        l=AddressLeases(f,"mock",e,pool=["192.0.2.20","192.0.2.21"] if mode=="nat" else [])
        s=GuestNICService(l,uplink_ip="198.51.100.10" if mode=="nat" else None)
        n=s.open(role,0)
        return f,e,l,s,n,RoutedDhcp(s)
    def frame(self,n,kind,**kw):
        return packet(bytes.fromhex(n.mac.replace(":","")),kind,**kw)
    def start(self,b,n,e,mode,now=0):
        self.assertIsNone(b.guest_frame(n,self.frame(n,DISCOVER),now))
        if mode=="nat":o=b.offer_local("mock",e,n,now)
        else:o=b.observe_upstream("mock",e,n,now,address="192.0.2.20",server="192.0.2.1",seconds=600)
        return o
    def select(self,b,n,o,now=0):
        self.assertIs(b.guest_frame(n,self.frame(n,REQUEST,address=str(o.address),server=str(o.server)),now),o)
    def test_all_guests_both_modes(self):
        for role in GUESTS:
            for mode in ("nat","proxy"):
                f,e,l,s,n,b=self.setup(mode,role)
                o=self.start(b,n,e,mode)
                self.assertFalse(s.status(n,0)["data_ready"])
                self.select(b,n,o)
                lease=b.confirm("mock",e,n,o,1,conflict_checked=True,upstream_confirmed=mode=="proxy")
                self.assertEqual(str(lease.address),"192.0.2.20")
                self.assertEqual(lease.source,"local" if mode=="nat" else "upstream")
                self.assertTrue(s.status(n,1)["data_ready"])
                self.assertIsNone(b.pending)
    def test_authority_and_conflict(self):
        f,e,l,s,n,b=self.setup("proxy")
        o=self.start(b,n,e,"proxy")
        with self.assertRaises(ValueError):b.offer_local("mock",e,n,0)
        self.select(b,n,o)
        for kwargs in ({},{"conflict_checked":True},{"upstream_confirmed":True}):
            with self.assertRaises(ValueError):b.confirm("mock",e,n,o,0,**kwargs)
        self.assertIsNone(s.status(n,0)["address"])
        with self.assertRaises(RuntimeError):b.confirm("foreign",e,n,o,0,conflict_checked=True,upstream_confirmed=True)
        b.confirm("mock",e,n,o,0,conflict_checked=True,upstream_confirmed=True)
    def test_nat_pool_reservation(self):
        f,e,l,s,n,b=self.setup()
        l.accept(l.request("ipmi",0),"192.0.2.20",0,source="local",seconds=100,conflict_checked=True)
        o=self.start(b,n,e,"nat")
        self.assertEqual(str(o.address),"192.0.2.21")
        with self.assertRaises(ValueError):b.observe_upstream("mock",e,n,0,address="192.0.2.21",server="192.0.2.1",seconds=10)
        self.select(b,n,o)
        b.confirm("mock",e,n,o,0,conflict_checked=True)
        self.assertEqual(str(f.addresses["ipmi"]),"192.0.2.20")
    def test_offer_selection_and_replay(self):
        f,e,l,s,n,b=self.setup()
        o=self.start(b,n,e,"nat")
        self.assertIs(b.guest_frame(n,self.frame(n,DISCOVER),0),o)
        with self.assertRaises(ValueError):b.confirm("mock",e,n,o,0,conflict_checked=True)
        with self.assertRaises(ValueError):b.guest_frame(n,self.frame(n,REQUEST,address="192.0.2.21"),0)
        self.select(b,n,o)
        with self.assertRaises(ValueError):b.confirm("mock",e,n,Offer(o.address,o.server,o.seconds,o.source),0,conflict_checked=True)
        b.confirm("mock",e,n,o,0,conflict_checked=True)
        with self.assertRaises(ValueError):b.confirm("mock",e,n,o,0,conflict_checked=True)
    def test_timeout_handoff_and_abort(self):
        for action in ("timeout","handoff","abort"):
            f,e,l,s,n,b=self.setup()
            o=self.start(b,n,e,"nat");self.select(b,n,o)
            if action=="handoff":f.activate("windows");s.open("windows",1)
            if action=="abort":b.abort("mock",e,n,1)
            with self.assertRaises(ValueError):b.confirm("mock",e,n,o,30 if action=="timeout" else 1,conflict_checked=True)
            self.assertNotIn("linux",f.addresses)
    def test_repeated_offer_and_late_conflict(self):
        f,e,l,s,n,b=self.setup()
        o=self.start(b,n,e,"nat")
        self.assertIs(b.offer_local("mock",e,n,0),o)
        self.select(b,n,o)
        l.accept(l.request("ipmi",1),str(o.address),1,source="local",seconds=100,conflict_checked=True)
        with self.assertRaises(ValueError):b.confirm("mock",e,n,o,1,conflict_checked=True)
        self.assertIsNone(s.status(n,1)["address"])
        self.assertEqual(f.addresses["ipmi"],o.address)

    def test_network_change_invalidates_pending(self):
        f,e,l,s,n,b=self.setup("proxy")
        o=self.start(b,n,e,"proxy");self.select(b,n,o)
        f.attach("mock",e,"other",Evidence(upstream=True),"198.51.100.0/24","198.51.100.1","nat")
        with self.assertRaises(RuntimeError):b.confirm("mock",e,n,o,1,conflict_checked=True,upstream_confirmed=True)
        self.assertNotIn("linux",f.addresses)

    def test_bridge_rejected(self):
        f,e,l,s,n,b=self.setup("bridge")
        with self.assertRaises(ValueError):b.guest_frame(n,self.frame(n,DISCOVER),0)

if __name__=="__main__":unittest.main()
