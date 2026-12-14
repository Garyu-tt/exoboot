import sys
import unittest
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools/exoboot"))
from skrillex_profile_bus import decode_profile, WIRE, MAX

def record(values=None, flags=0):
    if values is None:
        values = [130,130,130,128,128,2,2,256,1,2,128,1,128,1,128]
    return WIRE.pack(0x31504653,1,136,flags,*values)

class ProfileBus(unittest.TestCase):
    def test_record(self):
        p = decode_profile(record())
        self.assertEqual(p["counters"]["calls"],130)
        self.assertEqual(p["counters"]["full_syncs"],2)
        self.assertEqual(p["hit_attempt_percent"],98.4615)
        self.assertEqual(p["source"],"unverified-offline-record")
    def test_sizes_and_header(self):
        raw = record()
        for i in range(len(raw)):
            with self.assertRaises(ValueError): decode_profile(raw[:i])
        with self.assertRaises(ValueError): decode_profile(raw+b"x")
        for i in (0,4,8,12):
            bad = bytearray(raw); bad[i] ^= 2
            with self.assertRaises(ValueError): decode_profile(bad)
    def test_semantics(self):
        values = list(WIRE.unpack(record())[4:])
        for index,value in ((0,0),(3,129),(6,3),(8,3),(9,3),(11,129),(12,65537),(13,0),(14,0)):
            bad=values.copy();bad[index]=value
            with self.assertRaises(ValueError): decode_profile(record(bad))
        with self.assertRaises(ValueError): decode_profile(record(flags=1))
        values[0]=MAX
        self.assertIsNone(decode_profile(record(values,flags=1))["hit_attempt_percent"])
        self.assertIsNone(decode_profile(record([0]*15))["hit_attempt_percent"])

if __name__=="__main__":
    unittest.main()
