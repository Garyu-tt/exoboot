import sys,unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools/exoboot"))
from meapi_network_model import Fabric,Evidence
from meapi_address_leases import AddressLeases
from meapi_management_policy import ManagementPolicy,ChannelEvidence,Session,MAX_SESSIONS,MAX_REQUESTS
A="11111111-1111-4111-8111-111111111111"
B="22222222-2222-4222-8222-222222222222"
def evidence(principal=A,**kw):
    fields=dict(authenticated=True,confidential=True,management_only=True)
    fields.update(kw);return ChannelEvidence(principal,**fields)

class ManagementTests(unittest.TestCase):
    def setup(self,mode="proxy",grant=True):
        f=Fabric(b"synthetic-mgmt-id-0001")
        e=f.claim("mock")
        e=f.attach("mock",e,"lab",Evidence(upstream=True,proxy_validated=True),
                   "192.0.2.0/24","192.0.2.1",mode)
        l=AddressLeases(f,"mock",e,pool=["192.0.2.100"] if mode=="nat" else [])
        if grant:self.grant(l)
        return f,l,ManagementPolicy(l,(A,))
    def grant(self,l,now=0,seconds=60):
        return l.accept(l.request("ipmi",now),"192.0.2.100",now,source="local" if l.f.mode.value=="nat" else "upstream",
                        seconds=seconds,conflict_checked=True)
    def test_read_only_and_redacted(self):
        f,l,m=self.setup();s=m.open(evidence(),0)
        self.assertEqual(m.read(s,"network",0)["address"],"192.0.2.100")
        h=m.read(s,"health",0)
        self.assertFalse(h["physical_reachability_verified"])
        self.assertEqual(h["guest"],"exoboot")
        self.assertEqual(set(h),{"scope","epoch","management_address_assigned","guest","physical_reachability_verified"})
        for op in ("power","input","shell","update","scan","profiles","connect",None,[]):
            with self.assertRaises(PermissionError):m.read(s,op,0)
    def test_channel_evidence_required(self):
        f,l,m=self.setup()
        for e in (evidence(B),evidence(authenticated=False),evidence(confidential=False),
                  evidence(management_only=False),None,{"authenticated":True}):
            with self.assertRaises(PermissionError):m.open(e,0)
        with self.assertRaises(ValueError):evidence(authenticated=1)
    def test_no_lease_no_session(self):
        f,l,m=self.setup(grant=False)
        with self.assertRaises(PermissionError):m.open(evidence(),0)
        self.grant(l);self.assertIsInstance(m.open(evidence(),0),Session)
    def test_guest_handoff_preserves_management(self):
        f,l,m=self.setup();s=m.open(evidence(),0)
        f.activate("horizon");f.activate("windows");f.activate("linux")
        self.assertEqual(m.read(s,"health",1)["guest"],"linux")
        self.assertEqual(m.read(s,"network",1)["address"],"192.0.2.100")
    def test_expiry_and_reissue(self):
        f,l,m=self.setup();s=m.open(evidence(),0)
        l.release("ipmi",1);self.grant(l,1)
        with self.assertRaises(PermissionError):m.read(s,"health",1)
        s=m.open(evidence(),1)
        with self.assertRaises(PermissionError):m.read(s,"network",61)
    def test_epoch_change(self):
        f,l,m=self.setup();s=m.open(evidence(),0)
        f.attach("mock",l.epoch,"other",Evidence(upstream=True),"198.51.100.0/24","198.51.100.1","nat")
        with self.assertRaises(PermissionError):m.read(s,"health",1)
        with self.assertRaises(PermissionError):m.open(evidence(),1)
    def test_session_identity_not_forgeable_by_equal_fields(self):
        f,l,m=self.setup();s=m.open(evidence(),0)
        forged=Session(s.principal,s.epoch,s.lease_serial,s.expires)
        with self.assertRaises(PermissionError):m.read(forged,"health",0)
        m.close(s,0)
        with self.assertRaises(PermissionError):m.read(s,"health",0)
    def test_session_capacity_and_budget(self):
        f,l,m=self.setup();sessions=[m.open(evidence(),0) for _ in range(MAX_SESSIONS)]
        with self.assertRaises(PermissionError):m.open(evidence(),0)
        s=sessions[0]
        for _ in range(MAX_REQUESTS):m.read(s,"health",0)
        with self.assertRaises(PermissionError):m.read(s,"network",0)
        m.close(s,0);self.assertIsInstance(m.open(evidence(),0),Session)
    def test_session_expiry_and_revoke(self):
        f,l,m=self.setup();s=m.open(evidence(),0,seconds=2)
        with self.assertRaises(PermissionError):m.read(s,"health",2)
        s=m.open(evidence(),2);m.revoke(A,2)
        with self.assertRaises(PermissionError):m.read(s,"health",2)
        with self.assertRaises(PermissionError):m.open(evidence(),2)
    def test_clock_and_lifetime(self):
        f,l,m=self.setup("nat")
        for secs in (0,True,301):
            with self.assertRaises(ValueError):m.open(evidence(),0,seconds=secs)
        s=m.open(evidence(),2)
        with self.assertRaises(ValueError):m.read(s,"health",1)
