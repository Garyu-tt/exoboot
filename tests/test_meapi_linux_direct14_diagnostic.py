import hashlib
import struct
import sys
import unittest
from pathlib import Path

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools/exoboot"))
from meapi_admin import (Client,words,decode_linux_direct14_progress,
    linux_direct14_crc32c,LINUX_DIRECT14_DIAGNOSTIC_VERSION,
    LINUX_DIRECT14_TIMEOUT_MS,LD14_DIAGNOSTIC_RUNTIME_SHA,
    LINUX_DIRECT14_KERNEL_SHA,LINUX_DIRECT14_INITRAMFS_SHA,
    LINUX_DIRECT14_PROGRESS_MAGIC,LINUX_DIRECT14_INPUT)


def progress_timeout_snapshot():
    values=[0]*137
    values[88]=LINUX_DIRECT14_PROGRESS_MAGIC
    values[89]=37
    values[90]=13|(6<<8)
    values[91]=49152
    values[92]=(6<<16)|73
    values[93]=0x01012345
    values[94]=0
    values[95]=linux_direct14_crc32c(values[88:95])
    values[96:120]=LINUX_DIRECT14_INPUT
    values[120:137]=[3,12,0,0,0,0,0,0,0,0xf0000,0xef000,0,0,0,0,0,0]
    return values


def diagnostic_status(values):
    raw=struct.pack("<137I",*values)
    thermal_pack=40|(55<<8)|(52<<16)|(235<<24)
    header=words(2,4,1,3,21,600001,137,600000,0,5800,0,4,0x7e,
                 3,thermal_pack,121)
    power=words(2,4,0,0,8,1,2,6,1,0,6,2)
    line=words(0xb0201220,1,0,1,0,0xb0201220,1,1,0xb0201220,0,
               10,0x7ff,2,0,0)
    return (header+LD14_DIAGNOSTIC_RUNTIME_SHA+LINUX_DIRECT14_KERNEL_SHA+
        LINUX_DIRECT14_INITRAMFS_SHA+hashlib.sha256(raw).digest()+power+line)


class LinuxDirect14DiagnosticAdmin(unittest.TestCase):
    def test_progress_crc_and_shape(self):
        values=progress_timeout_snapshot()
        progress=decode_linux_direct14_progress(values)
        self.assertEqual(progress["sequence"],37)
        self.assertEqual(progress["phase"],13)
        self.assertEqual(progress["runner_status"],6)
        self.assertEqual(progress["runner_calls"],6)
        self.assertFalse(progress["runner_calls_saturated"])
        self.assertEqual(progress["heartbeat"],73)
        self.assertEqual(progress["unit"],"instructions")
        self.assertEqual(progress["retired"],49152)
        changed=list(values);changed[91]^=1
        self.assertIsNone(decode_linux_direct14_progress(changed))
        saturated=list(values);saturated[92]=(0xffff<<16)|74
        saturated[95]=linux_direct14_crc32c(saturated[88:95])
        decoded=decode_linux_direct14_progress(saturated)
        self.assertEqual(decoded["runner_calls"],0xffff)
        self.assertTrue(decoded["runner_calls_saturated"])
        changed=list(values);changed[90]=17
        changed[95]=linux_direct14_crc32c(changed[88:95])
        self.assertIsNone(decode_linux_direct14_progress(changed))

    def test_timeout_snapshot_is_diagnostic_only(self):
        values=progress_timeout_snapshot();raw=struct.pack("<137I",*values)
        status=diagnostic_status(values)
        def exchange(packet,seq):
            opcode=struct.unpack_from("<I",packet,24)[0]
            if opcode==0x21a:return 0,2,300,status
            self.assertEqual(opcode,0x21b)
            _,offset,count=struct.unpack_from("<3I",packet,28)
            return 0,offset,count,raw[4*offset:4*(offset+count)]
        client=Client(exchange,b"k"*32,7);client.nonce=b"n"*32
        result=client.linux_direct14_diagnostic_snapshot()
        self.assertFalse(result["strict_content_pass"])
        self.assertFalse(result["lifecycle_pass"])
        self.assertEqual(result["progress"]["progress_value"],49152)
        self.assertTrue(result["progress_valid"])
        self.assertEqual(result["status"]["thermal"]["armed_fan_duty"],235)
        self.assertEqual(result["status"]["thermal"]["sample_count"],121)

    def test_torn_progress_still_returns_immutable_timeout_snapshot(self):
        values=progress_timeout_snapshot();values[91]^=1
        raw=struct.pack("<137I",*values);status=diagnostic_status(values)
        def exchange(packet,seq):
            opcode=struct.unpack_from("<I",packet,24)[0]
            if opcode==0x21a:return 0,2,300,status
            _,offset,count=struct.unpack_from("<3I",packet,28)
            return 0,offset,count,raw[4*offset:4*(offset+count)]
        client=Client(exchange,b"k"*32,7);client.nonce=b"n"*32
        result=client.linux_direct14_diagnostic_snapshot()
        self.assertFalse(result["progress_valid"])
        self.assertIsNone(result["progress"])
        self.assertEqual(result["words"],values)

    def test_v1_and_v2_decoders_refuse_each_other(self):
        values=progress_timeout_snapshot();status=diagnostic_status(values)
        client=Client(lambda packet,seq:(0,2,300,status),b"k"*32,7)
        client.nonce=b"n"*32
        with self.assertRaisesRegex(ValueError,"status envelope"):
            client.linux_direct14_status()
        idle_v1=words(1,1,*([0]*14))+bytes(236)
        client.exchange=lambda packet,seq:(0,1,300,idle_v1)
        with self.assertRaisesRegex(ValueError,"status envelope"):
            client.linux_direct14_diagnostic_status()

    def test_diagnostic_start_requires_v2_idle(self):
        idle=words(LINUX_DIRECT14_DIAGNOSTIC_VERSION,1,*([0]*14))+bytes(236)
        calls=[]
        def exchange(packet,seq):
            request=struct.unpack_from("<3I",packet,24);calls.append(request[0])
            if request[0]==0x21a:return 0,2,300,idle
            self.assertEqual(request,(0x219,2,LINUX_DIRECT14_TIMEOUT_MS))
            return 0,2,LINUX_DIRECT14_TIMEOUT_MS,b""
        client=Client(exchange,b"k"*32,7);client.nonce=b"n"*32
        result=client.linux_direct14_diagnostic_start()
        self.assertEqual(result["version"],2)
        self.assertEqual(calls,[0x21a,0x219])

    def test_diagnostic_runtime_asset_contract_is_separate(self):
        data=(words(1,1,2,0,0,0,0x200000,3)+
              LD14_DIAGNOSTIC_RUNTIME_SHA*2)
        client=Client(lambda packet,seq:(0,1,96,data),b"k"*32,7)
        client.nonce=b"n"*32
        status=client.profile14_diagnostic_asset_status("runtime")
        self.assertEqual(status["expected_sha256"],
            "f14742d0fb014d0a3486f9ed3d4cf4c3136b5c98a6f9d579dc34e2207a52ecb6")
        with self.assertRaisesRegex(ValueError,"asset status"):
            client.profile14_asset_status("runtime")


if __name__=="__main__":unittest.main()
