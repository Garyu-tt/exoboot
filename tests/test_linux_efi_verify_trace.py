# SPDX-License-Identifier: GPL-2.0-only
import hashlib
import importlib.util
from pathlib import Path
import struct
import unittest

tool = Path(__file__).resolve().parents[1] / "tools" / "linux-efi-verify-trace.py"
spec = importlib.util.spec_from_file_location("linux_efi_verify_trace", tool)
checker = importlib.util.module_from_spec(spec)
spec.loader.exec_module(checker)


def image():
    data = bytearray(0x200)
    data[:2] = b"MZ"
    struct.pack_into("<I", data, 0x3C, 0x80)
    data[0x80:0x84] = b"PE\0\0"
    struct.pack_into("<HH", data, 0x84, 0x8664, 1)
    struct.pack_into("<H", data, 0x94, 2)
    struct.pack_into("<H", data, 0x98, 0x20B)
    section = 0x9A
    struct.pack_into("<IIII", data, section + 8, 4, 0x1000, 4, 0x100)
    struct.pack_into("<I", data, section + 36, 0x20000000)
    data[0x100:0x104] = b"\x90\x90\x90\xc3"
    return data


LOG = """LINUX_EFI_MAPPED base=10000 entry=11000
LINUX_EFI_STOP stage=budget retired=1 calls=0
LINUX_EFI_TRACE rip=11000 rva=1000
LINUX_EFI_INSN rip=11000 next=11001 flags=2 bytes=9090
LINUX_EFI_FINAL rip=11003 rsp=0
LINUX_EFI_STOP_BYTES c3
"""


class VerifyTrace(unittest.TestCase):
    def check(self, log=LOG, data=None, sha=None):
        data = image() if data is None else data
        return checker.verify_trace(data, log, sha or hashlib.sha256(data).hexdigest())

    def test_matches_file_bytes(self):
        self.assertEqual(self.check(), (1, 0x1003))

    def test_rejects_digest_and_byte_disagreement(self):
        with self.assertRaisesRegex(ValueError, "SHA-256"):
            self.check(sha="0" * 64)
        for wrong in (LOG.replace("bytes=9090", "bytes=9091"),
                      LOG.replace("BYTES c3", "BYTES 90")):
            with self.subTest(wrong=wrong), self.assertRaisesRegex(ValueError, "file bytes differ"):
                self.check(log=wrong)

    def test_refuses_unpaired_and_incomplete_logs(self):
        cases = (
            (LOG.replace("rva=1000", "rva=1001"), "RIP and RVA disagree"),
            (LOG.replace("INSN rip=11000", "INSN rip=11001"), "no matching checkpoint"),
            (LOG.replace("LINUX_EFI_STOP_BYTES c3", ""), "missing a complete trace"),
            (LOG + "LINUX_EFI_STOP_BYTES c3\n", "duplicate terminal"),
            (LOG.replace("bytes=9090", "bytes=90c"), "no matching checkpoint"),
        )
        for bad, message in cases:
            with self.subTest(message=message), self.assertRaisesRegex(ValueError, message):
                self.check(log=bad)

    def test_section_bounds_and_executable_mapping(self):
        with self.assertRaisesRegex(ValueError, "outside a file-backed"):
            self.check(log=LOG.replace("BYTES c3", "BYTES c390"))
        nonexec = image()
        struct.pack_into("<I", nonexec, 0x9A + 36, 0x40000000)
        with self.assertRaisesRegex(ValueError, "missing a file-backed executable section"):
            self.check(data=nonexec)
        truncated = image()[:0x102]
        with self.assertRaisesRegex(ValueError, "executable section exceeds file"):
            self.check(data=truncated)
