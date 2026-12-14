import struct
import unittest
from skrillex_profile_bus import WIRE, crc32c
from skrillex_live_profile import decode_live, interval

def record(seq=2,ticks=1000,hz=1000,n=1):
    values=[n,n*100,n*10,n*8,n*8,n*2,n*2,n*128,0,n*2,n*8,1,64,1,64]
    raw=struct.pack("<8I",seq,0x3156504c,1,44,1,ticks&0xffffffff,ticks>>32,hz)
    raw+=WIRE.pack(0x31504653,1,136,0,*values)+bytes(4)
    return raw+struct.pack("<I",crc32c(raw))

def capture(**kwargs):
    raw=record(**kwargs)
    return decode_live(raw,raw)

class LiveProfile(unittest.TestCase):
    def test_valid_interval(self):
        result=interval(capture(),capture(seq=8,ticks=2000,n=2))
        self.assertEqual(result["guest_ips"],100)
        self.assertEqual(result["hit_attempt_percent"],80)
        self.assertEqual(result["skipped_records"],2)
        self.assertEqual(result["delta"]["full_syncs"],2)
        self.assertEqual(result["source"],"unverified-offline-interval")
    def test_corruption(self):
        raw=record()
        for i in range(len(raw)):
            bad=bytearray(raw);bad[i]^=1
            with self.assertRaises(ValueError):decode_live(raw,bad)
            with self.assertRaises(ValueError):decode_live(bad,bad)
        for i in range(len(raw)):
            with self.assertRaises(ValueError):decode_live(raw[:i],raw[:i])
    def test_unstable_and_regression(self):
        for kwargs in (dict(seq=0),dict(seq=3),dict(hz=0),dict(n=0)):
            with self.assertRaises(ValueError):capture(**kwargs)
        before=capture(seq=8,ticks=2000,n=2)
        for kwargs in (dict(seq=8,ticks=3000,n=3),dict(seq=10,ticks=2000,n=3),
                       dict(seq=10,ticks=3000,n=1),dict(seq=10,ticks=3000,n=3,hz=2000)):
            with self.assertRaises(ValueError):interval(before,capture(**kwargs))
        self.assertIsNone(interval(before,capture(seq=10,ticks=3000,n=2))["hit_attempt_percent"])

if __name__=="__main__":
    unittest.main()
