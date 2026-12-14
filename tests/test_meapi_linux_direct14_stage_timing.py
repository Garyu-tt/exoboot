import struct
import unittest
from skrillex_profile_bus import crc32c
from skrillex_stage_timing import decode_timing, MAX

def fixture(values=(100,10,200,20,300,30,400,40),hz=1000000):
    r=[0]*137;r[15]=1;r[86]=0x3ff09a2b
    c=dict(full_syncs=10,short_syncs=20,emitted_blocks=20,native_blocks=40)
    raw=struct.pack("<8I8Q",0x31544c53,1,25,1,r[86],hz,0,0,*values)
    return raw+struct.pack("<I",crc32c(raw)),r,c

class StageTiming(unittest.TestCase):
    def test_shares(self):
        p=decode_timing(*fixture())
        self.assertEqual([s["measured_share_percent"] for s in p["stages"]],[10,20,30,40])
        self.assertEqual(p["largest_measured_stages"],["execute"])
        self.assertEqual(p["stages"][2]["mean_us"],10)
        self.assertFalse(p["calibrated"])
    def test_corruption(self):
        raw,r,c=fixture()
        for i in range(len(raw)):
            bad=bytearray(raw);bad[i]^=1
            with self.assertRaises(ValueError):decode_timing(bad,r,c)
        for i in range(len(raw)):
            with self.assertRaises(ValueError):decode_timing(raw[:i],r,c)
    def test_semantics(self):
        for values in ((MAX,1,1,20,300,30,400,40),(100,0,200,20,300,30,400,40),
                       (100,10,200,19,300,30,400,40),(100,10,200,20,300,29,400,40),
                       (100,10,200,20,300,30,400,39)):
            with self.assertRaises(ValueError):decode_timing(*fixture(values))
        with self.assertRaises(ValueError):decode_timing(*fixture(hz=0))
        p=decode_timing(*fixture((0,10,0,20,0,30,0,40)))
        self.assertEqual(p["largest_measured_stages"],[])
        self.assertTrue(all(s["measured_share_percent"] is None for s in p["stages"]))

if __name__=="__main__":
    unittest.main()
