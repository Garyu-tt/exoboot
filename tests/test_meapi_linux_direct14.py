import hashlib
import re
import struct
import sys
import unittest
from pathlib import Path

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools/exoboot"))
from meapi_admin import (Client,words,verify_linux_direct14,
    LINUX_DIRECT14_VERSION,LINUX_DIRECT14_TIMEOUT_MS,
    LINUX_DIRECT14_RUNTIME_SHA,LINUX_DIRECT14_KERNEL_SHA,
    LINUX_DIRECT14_INITRAMFS_SHA,LINUX_DIRECT14_REPORT_SHA,
    LINUX_DIRECT14_INPUT)


def exact_snapshot(native=False):
    header=(Path(__file__).resolve().parents[1]/
            "exoboot/remote/linux_direct14.h").read_text()
    block=header.split(
        "linux_direct14_expected_report[LINUX_DIRECT14_REPORT_WORDS]",1
    )[1].split("};",1)[0]
    # Resolve only the three conditional report constants. Keep the independent
    # reference digest and native digest checks below.
    constants = {
        "LINUX_DIRECT14_EXPECTED_FLAGS": 0x37f if native else 0x1ff,
        "LINUX_DIRECT14_EXPECTED_RUN_MODE": 1 if native else 0,
        "LINUX_DIRECT14_REPORT_CRC32C": 0x3ff09a2b if native else 0x6682f6a2,
    }
    for name, value in constants.items():
        block = block.replace(name, f"UINT32_C(0x{value:08x})")
    report=[int(value,16) for value in re.findall(
        r"UINT32_C\(0x([0-9a-fA-F]{8})\)",block)]
    if len(report)!=87:raise AssertionError(f"profile14 report has {len(report)} words")
    runtime=[5,12,0,0,0,0,0,0,0,0xf0000,0xef000,121840,1,0,1,constants["LINUX_DIRECT14_REPORT_CRC32C"]]
    values=report+[0]*9+list(LINUX_DIRECT14_INPUT)+runtime+[0x504f5453]
    if len(values)!=137:raise AssertionError(len(values))
    return values


def power_bytes():
    return words(2,4,0,0,8,1,2,6,1,0,6,2)


def line_bytes():
    return words(0xb0201220,1,0,1,0,0xb0201220,1,1,0xb0201220,0,
                 10,0x7ff,2,0,0)


def completed_status(values=None,**changes):
    values=exact_snapshot() if values is None else values
    raw=struct.pack("<137I",*values)
    fields=dict(version=1,state=3,run_id=1,verdict=1,error=0,elapsed=10260,
        mailbox_words=137,timeout=LINUX_DIRECT14_TIMEOUT_MS,stop=1,polls=103,
        quiesce=0,content=0,flags=0xfe,r0=0,r1=0,r2=0)
    fields.update(changes)
    header=words(*(fields[name] for name in ("version","state","run_id",
        "verdict","error","elapsed","mailbox_words","timeout","stop",
        "polls","quiesce","content","flags","r0","r1","r2")))
    return (header+LINUX_DIRECT14_RUNTIME_SHA+LINUX_DIRECT14_KERNEL_SHA+
        LINUX_DIRECT14_INITRAMFS_SHA+hashlib.sha256(raw).digest()+
        power_bytes()+line_bytes())


class LinuxDirect14Admin(unittest.TestCase):
    def test_native_report_is_distinct_and_exact(self):
        from meapi_admin import (LINUX_DIRECT15_NATIVE_REPORT_SHA,
                                 LINUX_DIRECT15_NATIVE_REPORT_CRC32C)
        values = exact_snapshot(native=True)
        self.assertEqual(hashlib.sha256(struct.pack("<87I", *values[:87])).digest(),
                         LINUX_DIRECT15_NATIVE_REPORT_SHA)
        self.assertTrue(verify_linux_direct14(values, LINUX_DIRECT15_NATIVE_REPORT_SHA,
                                              LINUX_DIRECT15_NATIVE_REPORT_CRC32C))
        self.assertFalse(verify_linux_direct14(values))
        self.assertFalse(verify_linux_direct14(exact_snapshot(),
                         LINUX_DIRECT15_NATIVE_REPORT_SHA, LINUX_DIRECT15_NATIVE_REPORT_CRC32C))
        for index in (7, 13, 86, 135, 136):
            changed = list(values)
            changed[index] ^= 1
            self.assertFalse(verify_linux_direct14(changed, LINUX_DIRECT15_NATIVE_REPORT_SHA,
                                                  LINUX_DIRECT15_NATIVE_REPORT_CRC32C))

    def test_native_variants_refuse_each_others_runtime_pin(self):
        from meapi_admin import (LD15_FIXED128_RUNTIME_SHA, LD15_NATIVE_RUNTIME_SHA,
                                 LINUX_DIRECT15_NATIVE_VERSION)
        version = LINUX_DIRECT15_NATIVE_VERSION
        status = completed_status(exact_snapshot(native=True), version=version)
        for fixed, selected, other in (
            (False, LD15_NATIVE_RUNTIME_SHA, LD15_FIXED128_RUNTIME_SHA),
            (True, LD15_FIXED128_RUNTIME_SHA, LD15_NATIVE_RUNTIME_SHA),
        ):
            with self.subTest(fixed128=fixed):
                good = status[:64] + selected + status[96:]
                bad = status[:64] + other + status[96:]
                client = Client(lambda packet, seq: (0, version, 300, good),
                                b"k"*32, 7, profile15_fixed128=fixed)
                client.nonce = b"n"*32
                self.assertEqual(client.linux_direct15_native_status()["runtime_sha256"],
                                 selected.hex())
                client.exchange = lambda packet, seq: (0, version, 300, bad)
                with self.assertRaisesRegex(ValueError, "completed state"):
                    client.linux_direct15_native_status()

    def test_native_start_validates_selected_asset_before_start(self):
        from meapi_admin import (LD14_ASSET_VERSION, LD15_FIXED128_RUNTIME_SHA,
                                 LD15_NATIVE_RUNTIME_SHA,
                                 LINUX_DIRECT14_TIMEOUT_MS,
                                 LINUX_DIRECT15_NATIVE_VERSION)
        version = LINUX_DIRECT15_NATIVE_VERSION
        idle = struct.pack("<2I", version, 1) + bytes(292)
        for fixed, selected, other in (
            (False, LD15_NATIVE_RUNTIME_SHA, LD15_FIXED128_RUNTIME_SHA),
            (True, LD15_FIXED128_RUNTIME_SHA, LD15_NATIVE_RUNTIME_SHA),
        ):
            cases = (
                ("ready", 2, 0, 0, 0, 3, selected, selected, None),
                ("other variant", 2, 0, 0, 0, 3, other, other, "asset status"),
                ("bad readback", 2, 0, 0, 0, 3, selected, other, "asset status"),
                ("not all ready", 2, 0, 0, 0, 1, selected, selected, "not ready"),
                ("missing", 1, 0, 0, 0, 1, selected, bytes(32), "not ready"),
                ("staging active", 2, 1, 1, 4096, 3, selected, selected, "asset status"),
            )
            for name, canonical, session, active, received, flags, expected, observed, error in cases:
                with self.subTest(fixed=fixed, case=name):
                    trace = []
                    asset = struct.pack("<8I", LD14_ASSET_VERSION, 1, canonical,
                                        session, active, received, 0x200000, flags)
                    asset += expected + observed

                    def exchange(packet, _seq):
                        opcode, arg = struct.unpack_from("<2I", packet, 24)
                        trace.append(opcode)
                        if opcode == 0x21a:
                            return 0, version, 300, idle
                        if opcode == 0x214:
                            self.assertEqual(arg, 1)
                            return 0, LD14_ASSET_VERSION, 96, asset
                        self.assertEqual((opcode, arg), (0x219, version))
                        self.assertIsNone(error, "START must not be sent on refusal")
                        return 0, version, LINUX_DIRECT14_TIMEOUT_MS, b""

                    client = Client(exchange, b"k" * 32, 7, profile15_fixed128=fixed)
                    client.nonce = b"n" * 32
                    if error:
                        with self.assertRaisesRegex(ValueError, error):
                            client.linux_direct15_native_start()
                        self.assertEqual(trace, [0x21a, 0x214])
                    else:
                        result = client.linux_direct15_native_start()
                        self.assertTrue(result["accepted"])
                        self.assertFalse(result["linux_boot"])
                        self.assertEqual(trace, [0x21a, 0x214, 0x219])

    def test_exact_content_verifier(self):
        values=exact_snapshot()
        self.assertEqual(hashlib.sha256(struct.pack("<87I",*values[:87])).digest(),
                         LINUX_DIRECT14_REPORT_SHA)
        self.assertTrue(verify_linux_direct14(values))
        for index in range(137):
            if index==131:continue
            changed=list(values);changed[index]^=1
            self.assertFalse(verify_linux_direct14(changed),index)
        changed=list(values);changed[131]=0
        self.assertFalse(verify_linux_direct14(changed))
        changed[131]=0xef001
        self.assertFalse(verify_linux_direct14(changed))
        self.assertFalse(verify_linux_direct14(values[:-1]))
        self.assertFalse(verify_linux_direct14(values[:-1]+[1<<32]))

    def test_start_status_read120_read17_status_immutable(self):
        values=exact_snapshot();raw=struct.pack("<137I",*values)
        status=completed_status(values)
        idle=words(LINUX_DIRECT14_VERSION,1,*([0]*14))+bytes(236)
        calls=[];started=False
        def exchange(packet,seq):
            nonlocal started
            opcode=struct.unpack_from("<I",packet,24)[0];calls.append(opcode)
            if opcode==0x219:
                self.assertEqual(struct.unpack_from("<3I",packet,24),
                    (0x219,LINUX_DIRECT14_VERSION,LINUX_DIRECT14_TIMEOUT_MS))
                started=True
                return 0,LINUX_DIRECT14_VERSION,LINUX_DIRECT14_TIMEOUT_MS,b""
            if opcode==0x21a:
                return 0,LINUX_DIRECT14_VERSION,300,status if started else idle
            if opcode==0x21b:
                run_id,offset,count=struct.unpack_from("<3I",packet,28)
                self.assertEqual(run_id,1)
                return 0,offset,count,raw[4*offset:4*(offset+count)]
            self.fail(f"unexpected opcode {opcode:x}")
        client=Client(exchange,b"k"*32,7);client.nonce=b"n"*32
        start=client.linux_direct14_start()
        self.assertTrue(start["expected_disconnect"])
        result=client.linux_direct14_snapshot()
        self.assertTrue(result["strict_content_pass"])
        self.assertTrue(result["lifecycle_pass"])
        self.assertFalse(result["linux_boot"])
        self.assertEqual(result["words"],values)
        self.assertEqual(calls,[0x21a,0x219,0x21a,0x21b,0x21b,0x21a])
        for args in ((0,0,1),(1,-1,1),(1,0,0),(1,0,121),(1,136,2)):
            with self.assertRaises(ValueError):client.linux_direct14_read(*args)

    def test_status_change_during_read_is_rejected(self):
        values=exact_snapshot();raw=struct.pack("<137I",*values)
        first=completed_status(values);second=completed_status(values,elapsed=10261)
        status_calls=0
        def exchange(packet,seq):
            nonlocal status_calls
            opcode=struct.unpack_from("<I",packet,24)[0]
            if opcode==0x21a:
                status_calls+=1
                return 0,1,300,first if status_calls==1 else second
            _,offset,count=struct.unpack_from("<3I",packet,28)
            return 0,offset,count,raw[4*offset:4*(offset+count)]
        client=Client(exchange,b"k"*32,7);client.nonce=b"n"*32
        with self.assertRaisesRegex(ValueError,"changed"):
            client.linux_direct14_snapshot()

    def test_timeout_snapshot_requires_stopped_invalidated_lifecycle(self):
        values=exact_snapshot();values[136]=0
        raw=struct.pack("<137I",*values)
        status=completed_status(values,state=4,verdict=3,error=21,
            elapsed=LINUX_DIRECT14_TIMEOUT_MS+1,stop=0,polls=6000,
            content=7,flags=0x7e)
        def exchange(packet,seq):
            opcode=struct.unpack_from("<I",packet,24)[0]
            if opcode==0x21a:return 0,1,300,status
            _,offset,count=struct.unpack_from("<3I",packet,28)
            return 0,offset,count,raw[4*offset:4*(offset+count)]
        client=Client(exchange,b"k"*32,7);client.nonce=b"n"*32
        result=client.linux_direct14_snapshot()
        self.assertFalse(result["strict_content_pass"])
        self.assertFalse(result["lifecycle_pass"])
        broken=completed_status(values,state=4,verdict=3,error=21,
            elapsed=LINUX_DIRECT14_TIMEOUT_MS+1,stop=0,polls=6000,
            mailbox_words=0,content=1,flags=0x72)
        client.exchange=lambda packet,seq:(0,1,300,broken)
        with self.assertRaisesRegex(ValueError,"timeout lifecycle"):
            client.linux_direct14_status()

    def test_completed_envelope_rejects_lifecycle_drift(self):
        bad=(completed_status(flags=0x7e),completed_status(content=1),
             completed_status(polls=0),completed_status(quiesce=1))
        client=Client(lambda packet,seq:(0,1,300,bad[0]),b"k"*32,7)
        client.nonce=b"n"*32
        for payload in bad:
            client.exchange=lambda packet,seq,payload=payload:(0,1,300,payload)
            with self.assertRaises(ValueError):client.linux_direct14_status()


if __name__=="__main__":unittest.main()
