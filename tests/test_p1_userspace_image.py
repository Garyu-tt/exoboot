#!/usr/bin/env python3
"""Reject unsafe ELF inputs and preserve deterministic newc records."""
import importlib.util
from pathlib import Path
import struct
import unittest

MODULE = Path(__file__).resolve().parents[1] / "tools/p1/build-userspace-probe.py"
spec = importlib.util.spec_from_file_location("p1_image", MODULE)
p1 = importlib.util.module_from_spec(spec)
spec.loader.exec_module(p1)


def elf(interp=b"/lib/ld-musl-x86_64.so.1\0"):
    data = bytearray(512)
    ident = b"\x7fELF\x02\x01\x01" + bytes(9)
    struct.pack_into("<16sHHIQQQIHHHHHH", data, 0, ident, 2, 62, 1, 0x400100,
                     64, 0, 0, 64, 56, 2, 0, 0, 0)
    struct.pack_into("<IIQQQQQQ", data, 64, 1, 5, 0, 0x400000, 0, 512, 512, 4096)
    struct.pack_into("<IIQQQQQQ", data, 120, 3, 4, 192, 0x4000c0, 0,
                     len(interp), len(interp), 1)
    data[192:192 + len(interp)] = interp
    return data


class ElfInputTests(unittest.TestCase):
    def test_interpreter_is_read_from_segment(self):
        self.assertEqual(p1.elf_info(elf())["interpreter"], p1.INTERPRETER)

    def test_truncated_program_headers_rejected(self):
        data = elf()
        struct.pack_into("<Q", data, 32, len(data) - 8)
        with self.assertRaisesRegex(ValueError, "program headers out of bounds"):
            p1.elf_info(data)

    def test_segment_claiming_missing_file_bytes_rejected(self):
        data = elf()
        struct.pack_into("<Q", data, 64 + 32, 513)
        struct.pack_into("<Q", data, 64 + 40, 513)
        with self.assertRaisesRegex(ValueError, "segment out of bounds"):
            p1.elf_info(data)

    def test_embedded_nul_interpreter_rejected(self):
        with self.assertRaisesRegex(ValueError, "interpreter string"):
            p1.elf_info(elf(b"/lib/ld\0garbage\0"))

    def test_wrong_architecture_rejected(self):
        data = elf()
        struct.pack_into("<H", data, 18, 183)
        with self.assertRaisesRegex(ValueError, "x86-64"):
            p1.elf_info(data)

    def test_entry_in_unbacked_memory_rejected(self):
        data = elf()
        struct.pack_into("<Q", data, 24, 0x400280)
        struct.pack_into("<Q", data, 64 + 40, 1024)
        with self.assertRaisesRegex(ValueError, "entry outside"):
            p1.elf_info(data)

    def test_newc_record_has_fixed_metadata_and_correct_alignment(self):
        data = p1.newc("lib/libc.so", 7, 0o100755, b"abc")
        self.assertEqual(data[:6], b"070701")
        fields = [int(data[i:i+8], 16) for i in range(6, 110, 8)]
        self.assertEqual(fields, [7, 0o100755, 0, 0, 1, 0, 3, 0, 0, 0, 0, 12, 0])
        self.assertEqual(data[110:122], b"lib/libc.so\0")
        self.assertEqual(data[124:], b"abc\0")
        self.assertEqual(len(data) % 4, 0)


if __name__ == "__main__":
    unittest.main()
