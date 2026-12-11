import sys,unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools/exoboot"))
from meapi_network_model import Fabric
from meapi_network_profiles import ProfileStore,NetworkProfile
from meapi_wlan_linux import AccessPoint
from meapi_virtual_wlan import VirtualWlan
A="11111111-1111-4111-8111-111111111111"
B="22222222-2222-4222-8222-222222222222"
REF="33333333-3333-4333-8333-333333333333"
MAC1="02:11:22:33:44:55"
MAC2="02:11:22:33:44:56"
def ap(mac=MAC1,active=True):
    return AccessPoint("Home",mac,5180,84,"WPA2",active)
class WlanTests(unittest.TestCase):
    def setUp(self):
        self.f=Fabric(b"synthetic-wlan-id-001")
        self.e=self.f.claim("mock")
        s=ProfileStore(tuple(NetworkProfile(n,b"Home".hex(),"wpa2-personal",REF) for n in (A,B)),A)
        self.w=VirtualWlan(self.f,s)
        self.c=self.w.client("exoboot",0)
        self.w.publish_scan("mock",self.e,(ap(),ap(MAC2,False)),{MAC1:A},0)
    def test_shared_scan_and_redacted_profiles(self):
        rows=self.w.scan(self.c,0)
        self.assertEqual(rows[0]["network_id"],A);self.assertIsNone(rows[1]["network_id"])
        self.assertNotIn(REF,repr(self.w.profiles(self.c,0)))
        self.f.activate("windows")
        with self.assertRaises(ValueError):self.w.scan(self.c,1)
        self.assertEqual(self.w.scan(self.w.client("windows",1),1),rows)
    def test_same_ssid_not_authorized_identity(self):
        with self.assertRaises(ValueError):self.w.request(self.c,B,MAC2,0)
        with self.assertRaises(ValueError):self.w.request(self.c,B,MAC1,0)
    def test_intent_is_not_association(self):
        q=self.w.request(self.c,A,MAC1,0)
        self.assertTrue(self.w.status(self.c,0)["pending"])
        self.assertFalse(self.w.status(self.c,0)["associated"])
        self.assertFalse(self.w.review("mock",self.e,q,1,approved=True)["executed"])
        self.assertFalse(self.w.status(self.c,1)["associated"])
        self.w.observe_link("mock",self.e,A,MAC1,1)
        self.assertTrue(self.w.status(self.c,1)["associated"])
        with self.assertRaises(ValueError):self.w.review("mock",self.e,q,1,approved=True)
    def test_link_survives_guest_handoff(self):
        self.w.observe_link("mock",self.e,A,MAC1,0)
        self.f.activate("horizon");self.f.activate("linux")
        c=self.w.client("linux",1)
        self.assertEqual(self.w.status(c,1)["network_id"],A)
        self.w.observe_link("mock",self.e,None,None,2)
        self.assertFalse(self.w.status(c,2)["associated"])
    def test_pending_cancel_on_guest_aba(self):
        q=self.w.request(self.c,A,MAC1,0)
        self.f.activate("windows");self.f.activate(None)
        with self.assertRaises(ValueError):self.w.review("mock",self.e,q,1,approved=True)
        with self.assertRaises(ValueError):self.w.status(self.c,1)
    def test_expiry_and_rescan(self):
        q=self.w.request(self.c,A,MAC1,0)
        with self.assertRaises(ValueError):self.w.review("mock",self.e,q,20,approved=True)
        q=self.w.request(self.c,A,MAC1,20)
        self.w.publish_scan("mock",self.e,(ap(),),{MAC1:A},21)
        with self.assertRaises(ValueError):self.w.review("mock",self.e,q,21,approved=True)
        self.assertEqual(self.w.scan(self.c,51),())
        with self.assertRaises(ValueError):self.w.request(self.c,A,MAC1,51)
    def test_owner_release(self):
        self.w.observe_link("mock",self.e,A,MAC1,0)
        self.f.release("mock",self.e);e=self.f.claim("other")
        c=self.w.client("exoboot",1)
        self.assertFalse(self.w.status(c,1)["associated"])
        self.assertEqual(self.w.scan(c,1),())
        with self.assertRaises(RuntimeError):self.w.publish_scan("mock",self.e,(ap(),),{MAC1:A},1)
    def test_reject_bad_scan_atomically(self):
        for rows,mapping in (((ap(),ap()),{}),((ap(),),{MAC2:A}),((ap(),),{MAC1:"unknown"}),((ap(),ap(MAC2)),{})):
            with self.assertRaises(ValueError):self.w.publish_scan("mock",self.e,rows,mapping,0)
        self.assertEqual(len(self.w.scan(self.c,0)),2)
    def test_denial_cancel_and_single_pending(self):
        q=self.w.request(self.c,A,MAC1,0)
        with self.assertRaises(ValueError):self.w.request(self.c,A,MAC1,0)
        self.assertIsNone(self.w.review("mock",self.e,q,0))
        q=self.w.request(self.c,A,MAC1,0);self.w.cancel(self.c,0)
        with self.assertRaises(ValueError):self.w.review("mock",self.e,q,0,approved=True)
    def test_unobserved_link(self):
        with self.assertRaises(ValueError):self.w.observe_link("mock",self.e,B,MAC2,0)
        self.w.publish_scan("mock",self.e,(ap(MAC1,False),),{MAC1:A},0)
        with self.assertRaises(ValueError):self.w.observe_link("mock",self.e,A,MAC1,0)

    def test_contradictory_and_stale_observation(self):
        self.w.observe_link("mock",self.e,A,MAC1,0)
        self.assertTrue(self.w.status(self.c,30)["observation_stale"])
        self.w.publish_scan("mock",self.e,(ap(MAC1,False),),{MAC1:A},31)
        status=self.w.status(self.c,31)
        self.assertFalse(status["associated"])
        self.assertFalse(status["observation_stale"])
