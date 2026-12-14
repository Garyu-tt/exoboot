import sys
import struct
import unittest
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools/exoboot"))
from skrillex_profile_bus import decode_profile, decode_terminal_profile, crc32c, WIRE, MAX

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

def terminal_fixture():
    r = [0]*137
    r[:8] = [0x34524b53,1,87,16,14,1,1,0x37f]
    r[8:12] = [600000,130,0,130]
    r[13] = r[15] = r[100] = 1
    r[86] = crc32c(struct.pack("<86I", *r[:86]))
    r[120:122] = [5,12]
    r[129:137] = [0xf0000,0xef000,0x10000,1,0,1,r[86],0x504f5453]
    payload = struct.pack("<5I",0x3150444c,1,40,1,r[86])+record()
    return payload+struct.pack("<I",crc32c(payload)),struct.pack("<137I",*r)

class TerminalProfile(unittest.TestCase):
    def test_valid(self):
        extension, report = terminal_fixture()
        p = decode_terminal_profile(extension,report)
        self.assertEqual(p["counters"]["retired"],130)
        self.assertEqual(p["source"],"unverified-offline-terminal-capture")
        self.assertEqual(crc32c(b"123456789"),0xe3069283)

    def test_corruption(self):
        extension, report = terminal_fixture()
        for i in range(len(extension)):
            bad=bytearray(extension);bad[i]^=1
            with self.assertRaises(ValueError):decode_terminal_profile(bad,report)
        for i in range(len(extension)):
            with self.assertRaises(ValueError):decode_terminal_profile(extension[:i],report)
        for i in range(len(report)):
            with self.assertRaises(ValueError):decode_terminal_profile(extension,report[:i])

    def test_counter_mismatch_with_valid_crc(self):
        extension, report = terminal_fixture()
        bad=bytearray(extension)
        struct.pack_into("<Q",bad,36,131)
        struct.pack_into("<I",bad,156,crc32c(bad[:156]))
        with self.assertRaises(ValueError):decode_terminal_profile(bad,report)

if __name__=="__main__":
    unittest.main()
