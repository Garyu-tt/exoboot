import sys,unittest,json,tempfile
from pathlib import Path
from unittest.mock import patch
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools/exoboot"))
from meapi_network_profiles import ProfileStore,NetworkProfile,EndpointProfile,MAX_BYTES
from meapi_network_model import Fabric,Mode,IPv4Profile,Evidence
A="11111111-1111-4111-8111-111111111111"
B="22222222-2222-4222-8222-222222222222"
REF="33333333-3333-4333-8333-333333333333"
def ep(role,address=None,mode=Mode.PROXY):
    return EndpointProfile(mode,role,IPv4Profile(address))
def network(i=A,**kw):
    args=dict(network_id=i,ssid_hex=b"Home".hex(),security="wpa2-personal",
              credential_ref=REF,auto_connect=True,priority=10,endpoints=())
    args.update(kw);return NetworkProfile(**args)

class ProfileTests(unittest.TestCase):
    def test_nyx_public_export(self):
        from wlan_profile_export import encode
        from uuid import UUID
        store=ProfileStore((network(ssid_hex="00ff235c"),network(B,security="open",credential_ref=None)),A)
        data=encode(store)
        self.assertEqual(data[:8],b"WPF1"+bytes((1,2,0,0)))
        self.assertEqual(len(data),8+2*68)
        self.assertEqual(data[8:24],UUID(A).bytes)
        self.assertEqual(data[24:40],UUID(REF).bytes)
        self.assertEqual(data[40:72],bytes.fromhex("00ff235c")+bytes(28))
        self.assertEqual(data[72:76],bytes((4,1,10,1)))
        self.assertEqual(data[92:108],bytes(16))
        self.assertEqual(data[140:144],bytes((4,0,10,1)))
        self.assertEqual(encode(ProfileStore()),b"WPF1"+bytes((1,0,0,0)))
        with self.assertRaises(ValueError):
            encode(ProfileStore(tuple(network(str(UUID(int=i+1))) for i in range(17))))


    def test_roundtrip(self):
        store=ProfileStore((network(endpoints=(ep("ipmi","192.0.2.100"),ep("windows"),ep("linux","192.0.2.103"))),),A)
        self.assertEqual(ProfileStore.decode(store.encode()),store)
        self.assertNotIn(REF,repr(store))
        self.assertNotIn("credential_ref",store.networks[0].summary())
    def test_same_ssid_different_identity(self):
        s=ProfileStore((network(),network(B,priority=99)),A)
        self.assertEqual([x.network_id for x in s.candidates([A,B])],[A,B])
        self.assertEqual([x.network_id for x in s.candidates([B])],[B])
        self.assertEqual(s.candidates(["unknown"]),())
    def test_no_autoconnect(self):
        s=ProfileStore((network(auto_connect=False),network(B)),A)
        self.assertEqual(s.candidates([A,B]),(s.get(B),))
    def test_per_mode_and_os(self):
        s=ProfileStore((network(endpoints=(ep("ipmi","192.0.2.100"),ep("windows"),
                 ep("linux","192.0.2.103"),ep("ipmi","10.0.0.100",Mode.NAT))),),A)
        f=Fabric(b"synthetic-profile-id-01")
        s.install(f);e=f.claim("mock")
        e=f.attach("mock",e,A,Evidence(proxy_validated=True,upstream=True),"192.0.2.0/24","192.0.2.1","proxy")
        f.activate("windows");self.assertIsNone(f.profile("windows").address)
        self.assertEqual(f.profile("ipmi").address,"192.0.2.100")
        f.activate("linux");self.assertEqual(f.profile("linux").address,"192.0.2.103")
        with self.assertRaises(ValueError):s.install(f)
        f.attach("mock",e,A,Evidence(upstream=True),"10.0.0.0/24","10.0.0.1","nat")
        self.assertEqual(f.profile("ipmi").address,"10.0.0.100")
    def test_invalid_metadata(self):
        for kw in (dict(ssid_hex=""),dict(ssid_hex="ab "*2),dict(ssid_hex="aa"*33),
                   dict(credential_ref="password"),dict(credential_ref=None),dict(priority=True),
                   dict(auto_connect=1),dict(security="unknown"),dict(security="open")):
            with self.subTest(kw=kw),self.assertRaises(ValueError):network(**kw)
        self.assertIsNone(network(security="open",credential_ref=None).credential_ref)
    def test_duplicates(self):
        with self.assertRaises(ValueError):ProfileStore((network(),network()))
        with self.assertRaises(ValueError):ProfileStore((network(),),B)
        with self.assertRaises(ValueError):network(endpoints=(ep("ipmi"),ep("ipmi")))
        with self.assertRaises(ValueError):network(endpoints=(ep("ipmi","192.0.2.100"),ep("linux","192.0.2.100")))
    def test_strict_json(self):
        s=ProfileStore((network(),),A)
        for data in (b'{"version":1,"version":1}',b'{}',b'x'*(MAX_BYTES+1),b'\xff'):
            with self.assertRaises(ValueError):ProfileStore.decode(data)
        obj=json.loads(s.encode());obj["networks"][0]["password"]="forbidden"
        with self.assertRaises(ValueError):ProfileStore.decode(json.dumps(obj).encode())
        obj=json.loads(s.encode());obj["version"]=True
        with self.assertRaises(ValueError):ProfileStore.decode(json.dumps(obj).encode())
    def test_restart_and_atomic_failure(self):
        old=ProfileStore((network(),),A);new=ProfileStore((network(B),),B)
        with tempfile.TemporaryDirectory() as tmp:
            path=Path(tmp)/"profiles.json";old.save(path)
            self.assertEqual(ProfileStore.load(path),old)
            with patch("meapi_network_profiles.os.replace",side_effect=OSError("simulated")):
                with self.assertRaises(OSError):new.save(path)
            self.assertEqual(ProfileStore.load(path),old)
            self.assertEqual(list(Path(tmp).iterdir()),[path])
            new.save(path);self.assertEqual(ProfileStore.load(path),new)
    def test_raw_ssid_octets(self):
        n=network(ssid_hex="00ff3a5c")
        self.assertEqual(ProfileStore.decode(ProfileStore((n,)).encode()).networks[0].ssid_hex,"00ff3a5c")

    def test_constructor_rejects_non_string_ipv4(self):
        with self.assertRaises(ValueError):
            EndpointProfile(Mode.PROXY,"ipmi",IPv4Profile(3221226084))
