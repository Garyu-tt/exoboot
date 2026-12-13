import hashlib
import struct
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools/exoboot"))
from meapi_admin import (Client,words,decode_linux_direct14_progress,
    linux_direct14_crc32c,LINUX_DIRECT14_CACHE_V3_VERSION,
    LINUX_DIRECT14_CACHE_V3_PROGRESS_PHASE_MAX,
    LINUX_DIRECT14_TIMEOUT_MS,LD14_CACHE_V3_RUNTIME_SHA,
    LD14_DIAGNOSTIC_RUNTIME_SHA,LINUX_DIRECT14_RUNTIME_SHA,
    LINUX_DIRECT14_KERNEL_SHA,LINUX_DIRECT14_INITRAMFS_SHA,
    LINUX_DIRECT14_PROGRESS_MAGIC,LINUX_DIRECT14_INPUT)


def cache_progress_snapshot(phase=18):
    values=[0]*137
    values[88]=LINUX_DIRECT14_PROGRESS_MAGIC
    values[89]=41
    values[90]=phase
    values[91]=0x80803519
    values[92]=(0x44ff<<16)|0x1835
    values[93]=0xb0208000
    values[94]=0
    values[95]=linux_direct14_crc32c(values[88:95])
    values[96:120]=LINUX_DIRECT14_INPUT
    values[120:137]=[3,12,0,0,0,0,0,0,0,0xf0000,0xef000,0,0,0,0,0,0]
    return values


def cache_status(values,version=LINUX_DIRECT14_CACHE_V3_VERSION,
                 runtime_sha=LD14_CACHE_V3_RUNTIME_SHA):
    raw=struct.pack("<137I",*values)
    thermal_pack=40|(55<<8)|(52<<16)|(235<<24)
    header=words(version,4,1,3,21,600001,137,600000,0,5800,0,4,0x7e,
                 3,thermal_pack,121)
    power=words(2,4,0,0,8,1,2,6,1,0,6,2)
    line=words(0xb0201220,1,0,1,0,0xb0201220,1,1,0xb0201220,0,
               10,0x7ff,2,0,0)
    return (header+runtime_sha+LINUX_DIRECT14_KERNEL_SHA+
        LINUX_DIRECT14_INITRAMFS_SHA+hashlib.sha256(raw).digest()+power+line)


class LinuxDirect14CacheV3Admin(unittest.TestCase):
    def test_v2_default_ceiling_and_explicit_v3_ceiling(self):
        for phase in (17,18,19):
            values=cache_progress_snapshot(phase)
            self.assertIsNone(decode_linux_direct14_progress(values))
            decoded=decode_linux_direct14_progress(
                values,LINUX_DIRECT14_CACHE_V3_PROGRESS_PHASE_MAX)
            self.assertEqual(decoded["phase"],phase)
            self.assertEqual(decoded["unit"],"registers")
            self.assertEqual(decoded["mmu_readback"],{
                "tcr_el3_low32":0x80803519,"mair_el3_low16":0x44ff,
                "sctlr_el3_low16":0x1835,"ttbr0_el3":0xb0208000})
        values=cache_progress_snapshot(20)
        self.assertIsNone(decode_linux_direct14_progress(
            values,LINUX_DIRECT14_CACHE_V3_PROGRESS_PHASE_MAX))
        with self.assertRaisesRegex(ValueError,"phase ceiling"):
            decode_linux_direct14_progress(values,18)

    def test_cache_v3_timeout_snapshot_is_never_boot_or_pass(self):
        values=cache_progress_snapshot();raw=struct.pack("<137I",*values)
        status=cache_status(values)
        def exchange(packet,seq):
            opcode=struct.unpack_from("<I",packet,24)[0]
            if opcode==0x21a:return 0,3,300,status
            self.assertEqual(opcode,0x21b)
            _,offset,count=struct.unpack_from("<3I",packet,28)
            return 0,offset,count,raw[4*offset:4*(offset+count)]
        client=Client(exchange,b"k"*32,7);client.nonce=b"n"*32
        result=client.linux_direct14_cache_v3_snapshot()
        self.assertFalse(result["strict_content_pass"])
        self.assertFalse(result["lifecycle_pass"])
        self.assertFalse(result["linux_boot"])
        self.assertEqual(result["checkpoint"],"page-fault-elf4-cache-v3")
        self.assertEqual(result["progress"]["phase"],18)

    def test_all_management_versions_refuse_each_other(self):
        values=cache_progress_snapshot();status=cache_status(values)
        client=Client(lambda packet,seq:(0,3,300,status),b"k"*32,7)
        client.nonce=b"n"*32
        with self.assertRaisesRegex(ValueError,"status envelope"):
            client.linux_direct14_status()
        with self.assertRaisesRegex(ValueError,"status envelope"):
            client.linux_direct14_diagnostic_status()
        for version,reader in ((1,client.linux_direct14_cache_v3_status),
                               (2,client.linux_direct14_cache_v3_status)):
            idle=words(version,1,*([0]*14))+bytes(236)
            client.exchange=lambda packet,seq,v=version,d=idle:(0,v,300,d)
            with self.assertRaisesRegex(ValueError,"status envelope"):
                reader()

    def test_cache_v3_start_requires_v3_idle_before_mutation(self):
        idle=words(3,1,*([0]*14))+bytes(236);calls=[]
        def exchange(packet,seq):
            request=struct.unpack_from("<3I",packet,24);calls.append(request[0])
            if request[0]==0x21a:return 0,3,300,idle
            self.assertEqual(request,(0x219,3,LINUX_DIRECT14_TIMEOUT_MS))
            return 0,3,LINUX_DIRECT14_TIMEOUT_MS,b""
        client=Client(exchange,b"k"*32,7);client.nonce=b"n"*32
        result=client.linux_direct14_cache_v3_start()
        self.assertEqual(result["version"],3)
        self.assertEqual(calls,[0x21a,0x219])

        calls.clear();idle_v2=words(2,1,*([0]*14))+bytes(236)
        client.exchange=lambda packet,seq:(calls.append(
            struct.unpack_from("<I",packet,24)[0]) or (0,2,300,idle_v2))
        with self.assertRaisesRegex(ValueError,"status envelope"):
            client.linux_direct14_cache_v3_start()
        self.assertEqual(calls,[0x21a])

    def test_cache_v3_asset_contract_is_separate_and_premutation(self):
        data=(words(1,1,2,0,0,0,0x200000,3)+
              LD14_CACHE_V3_RUNTIME_SHA*2)
        calls=[]
        def exchange(packet,seq):
            calls.append(struct.unpack_from("<I",packet,24)[0])
            return 0,1,96,data
        client=Client(exchange,b"k"*32,7);client.nonce=b"n"*32
        status=client.profile14_cache_v3_asset_status("runtime")
        self.assertEqual(status["expected_sha256"],
            "fc396a9f7adae01b340dcc32c765ae4bb3ac599532fc4bd2a507ca361226a90e")
        with self.assertRaisesRegex(ValueError,"asset status"):
            client.profile14_diagnostic_asset_status("runtime")
        with self.assertRaisesRegex(ValueError,"asset status"):
            client.profile14_asset_status("runtime")
        self.assertNotEqual(LD14_CACHE_V3_RUNTIME_SHA,LD14_DIAGNOSTIC_RUNTIME_SHA)
        self.assertNotEqual(LD14_CACHE_V3_RUNTIME_SHA,LINUX_DIRECT14_RUNTIME_SHA)

        with tempfile.TemporaryDirectory() as directory:
            path=Path(directory)/"wrong.bin"
            path.write_bytes(bytes(0x200000))
            calls.clear()
            with self.assertRaisesRegex(ValueError,"SHA256 mismatch"):
                client.profile14_stage_cache_v3_asset("runtime",path)
            self.assertEqual(calls,[])


if __name__=="__main__":unittest.main()
