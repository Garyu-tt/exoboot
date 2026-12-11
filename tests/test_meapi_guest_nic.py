import sys,unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools/exoboot"))
from meapi_network_model import Fabric,Evidence,GUESTS,IPv4Profile
from meapi_address_leases import AddressLeases
from meapi_guest_nic import GuestNICService,GuestNIC
from meapi_network_transport import Packet
from meapi_ipv4_routes import Tuple4


class GuestNicTests(unittest.TestCase):
    def setup(self,role="linux",mode="bridge"):
        f=Fabric(b"synthetic-guest-nic-id")
        e=f.claim("resident")
        e=f.attach("resident",e,"lab",Evidence(True,True,True),
                   "192.0.2.0/24",None if mode=="isolated" else "192.0.2.1",mode)
        f.activate(role)
        l=AddressLeases(f,"resident",e,pool=["192.0.2.20"] if mode in ("nat","isolated") else [])
        s=GuestNICService(l,uplink_ip="198.51.100.10" if mode=="nat" else None)
        return f,e,l,s

    def grant(self,s,e,nic,now=0,seconds=10):
        req=s.request_address(nic,now)
        source="local" if s.f.mode.value in ("nat","isolated") else "upstream"
        return s.observe_address("resident",e,req,"192.0.2.20",now,source=source,
                                 seconds=seconds,conflict_checked=True)

    def test_every_guest_mode_before_and_after_address(self):
        for role in GUESTS:
            for mode in ("bridge","proxy","nat","isolated"):
                f,e,l,s=self.setup(role,mode)
                n=s.open(role,0);before=s.status(n,0)
                self.assertEqual(before["model_carrier"],mode!="isolated")
                self.assertEqual(before["address_method"],"dhcp")
                self.assertIsNone(before["address"])
                self.assertFalse(before["data_ready"])
                self.assertFalse(s.send(n,b"not a frame",0))
                self.assertIsNone(s.receive(n,0))
                self.grant(s,e,n)
                after=s.status(n,0)
                self.assertEqual(after["mac"],before["mac"])
                self.assertEqual(after["address"],"192.0.2.20")
                self.assertEqual(after["data_ready"],mode!="isolated")
                self.assertEqual(after["address_source"],"local" if mode in ("nat","isolated") else "upstream")
                self.assertFalse(any("password" in k or "secret" in k for k in after))

    def test_upstream_bridge_roundtrip(self):
        f,e,l,s=self.setup()
        n=s.open("linux",0);self.grant(s,e,n)
        mac=bytes.fromhex(n.mac.replace(":",""))
        peer=bytes.fromhex("021122334455")
        tx=peer+mac+b"\x08\x00"+b"test"
        rx=mac+peer+b"\x08\x00"+b"reply"
        self.assertTrue(s.send(n,tx,0))
        u=s.transport.token("uplink",0)
        self.assertEqual(s.transport.receive(u,0),tx)
        self.assertTrue(s.transport.ingest(u,rx,0))
        self.assertEqual(s.receive(n,0),rx)

    def test_routed_roundtrip(self):
        for mode in ("proxy","nat"):
            f,e,l,s=self.setup(mode=mode)
            n=s.open("linux",0);self.grant(s,e,n)
            p=Packet(Tuple4("tcp","192.0.2.20",1234,"203.0.113.8",443),b"test")
            self.assertTrue(s.send(n,p,0))
            u=s.transport.token("uplink",0);out=s.transport.receive(u,0)
            self.assertTrue(s.transport.ingest(u,Packet(out.endpoint.reverse(),b"reply"),0))
            self.assertEqual(s.receive(n,0),Packet(p.endpoint.reverse(),b"reply"))

    def test_handoff_preserves_uplink_and_mac_but_not_guest_handle(self):
        f,e,l,s=self.setup()
        a=s.open("linux",0);req=s.request_address(a,0)
        self.grant(s,e,a)
        f.activate("windows")
        b=s.open("windows",1)
        self.assertEqual(f.epoch,e);self.assertEqual(f.network_id,"lab")
        self.assertNotEqual(a.mac,b.mac)
        self.assertIsNone(s.status(b,1)["address"])
        with self.assertRaises(ValueError):s.status(a,1)
        f.activate("linux")
        a2=s.open("linux",2)
        self.assertEqual(a2.mac,a.mac);self.assertIsNot(a2,a)
        self.assertIsNone(s.status(a2,2)["address"])
        with self.assertRaises(ValueError):s.observe_address("resident",e,req,"192.0.2.20",2,
                    source="upstream",seconds=10,conflict_checked=True)
        self.grant(s,e,a2,2)
        self.assertEqual(s.status(a2,2)["address"],"192.0.2.20")

    def test_ipmi_address_survives_guest_handoff(self):
        f,e,l,s=self.setup()
        l.accept(l.request("ipmi",0),"192.0.2.10",0,source="upstream",
                 seconds=100,conflict_checked=True)
        n=s.open("linux",0);self.grant(s,e,n)
        f.activate("horizon")
        h=s.open("horizon",1)
        self.assertIsNone(s.status(h,1)["address"])
        self.assertEqual(str(f.addresses["ipmi"]),"192.0.2.10")
        self.assertEqual(l.leases["ipmi"].expires,100)
        self.assertEqual(f.owner,"resident")
        with self.assertRaises(ValueError):s.status(n,1)

    def test_lease_expires_without_unplugging(self):
        f,e,l,s=self.setup()
        n=s.open("linux",0);self.grant(s,e,n,seconds=1)
        self.assertTrue(s.status(n,1)["model_carrier"])
        self.assertFalse(s.status(n,1)["data_ready"])
        self.assertIsNone(s.status(n,1)["address"])
        self.grant(s,e,n,1)
        self.assertTrue(s.status(n,1)["data_ready"])

    def test_foreign_handle_owner_and_address_authority(self):
        f,e,l,s=self.setup()
        n=s.open("linux",0);req=s.request_address(n,0)
        with self.assertRaises(ValueError):s.open("ipmi",0)
        with self.assertRaises(ValueError):s.status(GuestNIC(n.role,n.mac,n.revision),0)
        with self.assertRaises(RuntimeError):s.observe_address("foreign",e,req,"192.0.2.20",0,
                    source="upstream",seconds=10,conflict_checked=True)
        with self.assertRaises(ValueError):s.observe_address("resident",e,req,"192.0.2.20",0,
                    source="local",seconds=10,conflict_checked=True)
        with self.assertRaises(ValueError):s.observe_address("resident",e,req,"192.0.2.20",0,
                    source="upstream",seconds=10)
        self.assertIsNone(s.status(n,0)["address"])

    def test_static_and_attachment_change(self):
        f,e,l,s=self.setup()
        f.set_profile("lab","bridge","linux",IPv4Profile("192.0.2.21","192.0.2.1"))
        n=s.open("linux",0)
        self.assertEqual(s.status(n,0)["address_method"],"static")
        req=s.request_address(n,0)
        s.observe_address("resident",e,req,"192.0.2.21",0,source="static",conflict_checked=True)
        self.assertEqual(s.status(n,0)["address"],"192.0.2.21")
        f.attach("resident",e,"other",Evidence(upstream=True),"192.0.2.0/24","192.0.2.1","nat")
        with self.assertRaises(ValueError):s.status(n,1)
        with self.assertRaises(ValueError):s.open("linux",1)

if __name__=="__main__":unittest.main()
