import sys,tempfile,unittest,struct,hashlib
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools/exoboot"))
from nyx_ab_init import provision,record,MAGIC,inspect,decode_record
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
            status=inspect(root)
            self.assertEqual((status["confirmed_slot"],status["trial_slot"],status["attempts_remaining"]),("A","B",2))
            self.assertTrue(all(x["matches_journal"] for x in status["slots"].values()))
            self.assertEqual(status["record_index"],0)
            j1=root/"exoboot/nyx-ab.1";j1.write_bytes(r)
            self.assertEqual(inspect(root)["journal_state"],"ambiguous")
            j1.write_bytes(b"corrupt")
            self.assertEqual(inspect(root)["record_index"],0)
            (d/"exoboot-nyx-b.bin").write_bytes(b+b"x")
            self.assertFalse(inspect(root)["slots"]["B"]["matches_journal"])
            self.assertEqual(j1.read_bytes(),b"corrupt")
            from unittest.mock import patch
            read_bytes=Path.read_bytes
            def broken(path):
                if path==j1:raise OSError("simulated SD I/O error")
                return read_bytes(path)
            with patch.object(Path,"read_bytes",broken):
                report=inspect(root)
                self.assertEqual(report["journal_state"],"io_error")
                self.assertNotIn("confirmed_slot",report)
            for i in range(88):
                bad=bytearray(r);bad[i]^=1
                with self.assertRaises(ValueError):decode_record(bad)
    def test_record(self):
        r=record(bytes([1])*32)
        self.assertEqual(struct.unpack_from("<5I",r),(MAGIC,1,0,2,0))
        with self.assertRaises(ValueError):record(bytes(32))
if __name__=="__main__":unittest.main()
