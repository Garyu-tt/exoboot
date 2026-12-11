import hashlib,json,shutil,ssl,subprocess,sys,tempfile,unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools/exoboot"))
from meapi_management_tls_lab import LabSession,ALPN
from meapi_management_policy import ManagementPolicy
from meapi_network_model import Fabric,Evidence
from meapi_address_leases import AddressLeases

A="11111111-1111-4111-8111-111111111111"

class TlsLabTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        openssl=shutil.which("openssl")
        if not openssl or not ssl.HAS_TLSv1_3:
            raise unittest.SkipTest("openssl CLI and TLS 1.3 required")
        cls.tmp=tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.tmp.cleanup)
        cls.root=Path(cls.tmp.name)
        def run(*args):
            subprocess.run([openssl,*args],cwd=cls.root,check=True,timeout=15,
                           stdout=subprocess.PIPE,stderr=subprocess.PIPE)
        run("req","-x509","-newkey","ec","-pkeyopt","ec_paramgen_curve:prime256v1",
            "-nodes","-keyout","ca.key","-out","ca.pem","-days","2","-subj","/CN=MEAPI test CA",
            "-addext","keyUsage=critical,keyCertSign,cRLSign")
        for name in ("server","client","other"):
            run("req","-new","-newkey","ec","-pkeyopt","ec_paramgen_curve:prime256v1",
                "-nodes","-keyout",name+".key","-out",name+".csr","-subj","/CN="+name)
            ext="extendedKeyUsage=serverAuth\nsubjectAltName=DNS:server\n" if name=="server" else "extendedKeyUsage=clientAuth\n"
            (cls.root/(name+".ext")).write_text("basicConstraints=critical,CA:FALSE\nkeyUsage=critical,digitalSignature\nsubjectKeyIdentifier=hash\nauthorityKeyIdentifier=keyid,issuer\n"+ext,encoding="ascii")
            run("x509","-req","-in",name+".csr","-CA","ca.pem","-CAkey","ca.key",
                "-CAcreateserial","-out",name+".pem","-days","2","-extfile",name+".ext")
        cls.pin=hashlib.sha256(ssl.PEM_cert_to_DER_cert((cls.root/"client.pem").read_text())).digest()
    def setUp(self):
        f=Fabric(b"synthetic-tls-lab-001")
        e=f.claim("mock")
        e=f.attach("mock",e,"lab",Evidence(upstream=True,proxy_validated=True),
                   "192.0.2.0/24","192.0.2.1","proxy")
        self.leases=AddressLeases(f,"mock",e)
        self.leases.accept(self.leases.request("ipmi",0),"192.0.2.100",0,source="upstream",seconds=60,conflict_checked=True)
        self.policy=ManagementPolicy(self.leases,(A,))
    def peers(self,name="client",alpn=ALPN,required=True):
        s=ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        s.minimum_version=ssl.TLSVersion.TLSv1_3
        s.load_cert_chain(str(self.root/"server.pem"),str(self.root/"server.key"))
        s.load_verify_locations(str(self.root/"ca.pem"))
        s.verify_mode=ssl.CERT_REQUIRED if required else ssl.CERT_NONE
        s.set_alpn_protocols([ALPN])
        c=ssl.create_default_context(cafile=str(self.root/"ca.pem"))
        c.minimum_version=ssl.TLSVersion.TLSv1_3
        c.set_alpn_protocols([alpn])
        if name:c.load_cert_chain(str(self.root/(name+".pem")),str(self.root/(name+".key")))
        self.si,self.so,self.ci,self.co=(ssl.MemoryBIO() for _ in range(4))
        self.server=s.wrap_bio(self.si,self.so,server_side=True)
        self.client=c.wrap_bio(self.ci,self.co,server_hostname="server")
        done=set()
        for _ in range(32):
            for peer in (self.client,self.server):
                if peer not in done:
                    try:peer.do_handshake();done.add(peer)
                    except ssl.SSLWantReadError:pass
                self.pump()
            if len(done)==2:return
        self.fail("TLS handshake did not finish")
    def pump(self):
        if self.co.pending:self.si.write(self.co.read())
        if self.so.pending:self.ci.write(self.so.read())
    def open(self):
        return LabSession(self.server,self.policy,{self.pin:A},0)
    def command(self,session,op,now):
        self.client.write(op);self.pump()
        ok=session.step(now);self.pump()
        return ok
    def reply(self):
        prefix=self.client.read(2)
        n=int.from_bytes(prefix,"big")
        return json.loads(self.client.read(n))
    def test_mutual_tls_encrypted_roundtrip(self):
        self.peers();s=self.open()
        self.assertEqual(self.server.version(),"TLSv1.3")
        self.assertFalse(s.step(0))
        self.client.write(b"H")
        cipher=self.co.read();self.assertNotEqual(cipher,b"H")
        self.si.write(cipher)
        self.assertTrue(s.step(0))
        cipher=self.so.read()
        self.assertNotIn(b"management_address_assigned",cipher)
        self.ci.write(cipher)
        self.assertFalse(self.reply()["physical_reachability_verified"])
        self.assertTrue(self.command(s,b"N",1))
        self.assertEqual(self.reply()["address"],"192.0.2.100")
        s.close(1)
    def test_valid_ca_but_unpinned(self):
        self.peers("other")
        with self.assertRaises(PermissionError):self.open()
    def test_missing_client_cert(self):
        with self.assertRaises(ssl.SSLError):self.peers(None)
    def test_unverified_context_denied(self):
        self.peers(required=False)
        with self.assertRaises(PermissionError):self.open()
    def test_wrong_alpn(self):
        self.peers(alpn="wrong-protocol")
        with self.assertRaises(PermissionError):self.open()
    def test_unknown_opcode_closes(self):
        self.peers();s=self.open()
        self.assertFalse(self.command(s,b"P",0));self.assertTrue(s.closed)
        self.assertFalse(self.policy.sessions)
        self.assertFalse(s.step(1))
    def test_lease_expiry_closes(self):
        self.peers();s=self.open()
        self.assertFalse(self.command(s,b"H",60));self.assertTrue(s.closed)
    def test_revocation_closes(self):
        self.peers();s=self.open()
        self.policy.revoke(A,1)
        self.assertFalse(self.command(s,b"N",1));self.assertTrue(s.closed)
