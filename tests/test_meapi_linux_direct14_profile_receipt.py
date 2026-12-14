# SPDX-License-Identifier: GPL-2.0-only
import hashlib
import struct
import unittest
from test_meapi_linux_direct14 import exact_snapshot, completed_status
from meapi_admin import Client, LD15_PROFILE_RUNTIME_SHA, LD15_FIXED128_RUNTIME_SHA, CommandRejected
from skrillex_profile_bus import WIRE, crc32c

class ProfileReceipt(unittest.TestCase):
    def fixture(self):
        r=exact_snapshot(native=True)
        raw=struct.pack("<137I",*r)
        status=completed_status(r,version=4)
        status=status[:64]+LD15_PROFILE_RUNTIME_SHA+status[96:]
        values=[r[11],r[9],100,90,90,10,10,1280,2,10,90,8,1024,8,1024]
        payload=struct.pack("<5I",0x3150444c,1,40,1,r[86])+WIRE.pack(0x31504653,1,136,0,*values)
        extension=payload+struct.pack("<I",crc32c(payload))
        receipt=struct.pack("<2I",1,1)+LD15_PROFILE_RUNTIME_SHA+hashlib.sha256(raw).digest()+hashlib.sha256(extension).digest()+extension
        return raw,status,receipt

    def run_case(self,mutate=None,change_status=False,deny=False):
        raw,status,receipt=self.fixture()
        calls=[]
        def exchange(body,auth=True):
            self.assertTrue(auth)
            op,*args=struct.unpack("<"+"I"*(len(body)//4),body)
            calls.append(op)
            if op==0x21a:
                if change_status and calls.count(op)==3:
                    changed=bytearray(status)
                    struct.pack_into("<I",changed,20,10261)
                    return 0,4,300,bytes(changed)
                return 0,4,300,status
            if op==0x21b:
                run,offset,count=args
                self.assertEqual(run,1)
                return 0,offset,count,raw[4*offset:4*(offset+count)]
            self.assertEqual((op,args),(0x21e,[1]))
            if deny:raise CommandRejected(op,(2,0,0,b""))
            return 0,1,264,mutate(receipt) if mutate else receipt
        c=Client(None,b"k"*32,7)
        c.request=exchange
        result=c.linux_direct15_profile_snapshot()
        self.assertEqual(calls,[0x21a,0x21b,0x21b,0x21a,0x21e,0x21a])
        return result

    def test_valid(self):
        r=self.run_case()
        p=r["runtime_profile"]
        self.assertEqual(p["source"],"authenticated-meapi-terminal-receipt")
        self.assertEqual(p["runtime_sha256"],LD15_PROFILE_RUNTIME_SHA.hex())
        self.assertEqual(p["hit_attempt_percent"],90.0)
        self.assertFalse(r["linux_boot"])

    def test_corrupt_receipt(self):
        for i in range(264):
            def mutate(raw):
                b=bytearray(raw);b[i]^=1;return bytes(b)
            with self.subTest(offset=i),self.assertRaises(ValueError):
                self.run_case(mutate)
        with self.assertRaises(ValueError):
            self.run_case(lambda raw:raw[:8]+LD15_FIXED128_RUNTIME_SHA+raw[40:])
        with self.assertRaises(ValueError):
            self.run_case(lambda raw:raw[:-1])
        with self.assertRaises(ValueError):
            self.run_case(change_status=True)
        with self.assertRaises(CommandRejected):
            self.run_case(deny=True)

if __name__=="__main__":
    unittest.main()
