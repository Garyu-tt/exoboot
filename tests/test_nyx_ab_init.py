import sys,tempfile,unittest,struct,hashlib
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools/exoboot"))
from nyx_ab_init import provision,record,MAGIC
class Init(unittest.TestCase):
    def test_provision(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp);d=root/"bootloader/sys";d.mkdir(parents=True);(root/"exoboot").mkdir()
            a=bytearray(160);a[152:160]=b"GCTC195N";b=a+b"new"
            legacy=d/"exoboot-nyx.bin";legacy.write_bytes(a)
            candidate=root/"new.bin";candidate.write_bytes(b)
            got=provision(root,candidate)
            self.assertTrue(got["trial"]);self.assertEqual(legacy.read_bytes(),a)
            self.assertEqual((d/"exoboot-nyx-a.bin").read_bytes(),a)
            self.assertEqual((d/"exoboot-nyx-b.bin").read_bytes(),b)
            r=(root/"exoboot/nyx-ab.0").read_bytes()
            self.assertEqual(len(r),88);self.assertEqual(struct.unpack_from("<5I",r),(MAGIC,1,0,1,2))
            self.assertEqual(r[20:52],hashlib.sha256(a).digest())
            self.assertEqual(r[52:84],hashlib.sha256(b).digest())
            with self.assertRaises(FileExistsError):provision(root,candidate)
    def test_record(self):
        r=record(bytes([1])*32)
        self.assertEqual(struct.unpack_from("<5I",r),(MAGIC,1,0,2,0))
        with self.assertRaises(ValueError):record(bytes(32))
if __name__=="__main__":unittest.main()
