# SPDX-License-Identifier: GPL-2.0-only
import hashlib
import struct
import unittest
from test_meapi_linux_direct14 import exact_snapshot, completed_status
from meapi_admin import Client, LD15_NATIVE_RUNTIME_SHA, LD15_FIXED128_RUNTIME_SHA
from skrillex_profiler import profile_snapshot

class RuntimeProfiler(unittest.TestCase):
    def snapshot(self, fixed=False, elapsed=10260):
        values=exact_snapshot(native=True)
        raw=struct.pack("<137I",*values)
        digest=LD15_FIXED128_RUNTIME_SHA if fixed else LD15_NATIVE_RUNTIME_SHA
        status=completed_status(values,version=4,elapsed=elapsed)
        status=status[:64]+digest+status[96:]
        calls=[]
        def exchange(packet,seq):
            opcode=struct.unpack_from("<I",packet,24)[0]
            calls.append(opcode)
            if opcode==0x21a:
                return 0,4,300,status
            self.assertEqual(opcode,0x21b)
            run,offset,count=struct.unpack_from("<3I",packet,28)
            self.assertEqual(run,1)
            return 0,offset,count,raw[4*offset:4*(offset+count)]
        client=Client(exchange,b"k"*32,7,profile15_fixed128=fixed)
        client.nonce=b"n"*32
        result=client.linux_direct15_native_snapshot()
        self.assertEqual(calls,[0x21a,0x21b,0x21b,0x21a])
        return result

    def test_both_variants(self):
        for fixed in (False,True):
            for elapsed in (100,10260,600000,610000):
                with self.subTest(fixed=fixed,elapsed=elapsed):
                    r=self.snapshot(fixed,elapsed)
                    p=r["profiler"]
                    self.assertTrue(p["available"])
                    self.assertEqual(p["variant"],"fixed128" if fixed else "native-v4")
                    self.assertEqual(p["configured"]["fixed_cache_slots"],128 if fixed else None)
                    self.assertEqual(p["configured"]["executable_arena_bytes"],8388608)
                    self.assertEqual(p["observed"]["retired_guest_instructions"],r["words"][9])
                    self.assertEqual(p["observed"]["guest_instructions_per_job_second"],
                                     round(r["words"][9]*1000/elapsed,2))
                    self.assertEqual(p["observed"]["stack_high_water_bytes"],121840)
                    self.assertEqual(p["observed"]["allocation_calls"],0)
                    for k in ("cache_hits","cache_misses","native_blocks","full_sync_calls",
                              "sync_elapsed_us","arena_used_bytes"):
                        self.assertIsNone(p["observed"][k])
                    self.assertFalse(p["linux_boot"])

    def test_rejection_and_unknown_identity(self):
        for field,value in (("state",4),("verdict",2),("quarantined",True),
                            ("stop_observed",False),("runtime_sha256","00"*32)):
            r=self.snapshot()
            r["status"][field]=value
            p=profile_snapshot(r)
            self.assertFalse(p["available"])
            self.assertTrue(all(x is None for x in p["observed"].values()))
        r=self.snapshot();r["strict_content_pass"]=False
        self.assertFalse(profile_snapshot(r)["available"])

    def test_corrupt_or_incoherent_receipt(self):
        r=self.snapshot();r["words"][9]^=1
        with self.assertRaisesRegex(ValueError,"digest mismatch"):profile_snapshot(r)
        for index,value in ((131,0),(131,0xf0000),(132,0),(133,1),(11,0),(13,0)):
            r=self.snapshot();r["words"][index]=value
            r["status"]["snapshot_sha256"]=hashlib.sha256(struct.pack("<137I",*r["words"])).hexdigest()
            with self.assertRaises(ValueError):profile_snapshot(r)

if __name__=="__main__":
    unittest.main()
