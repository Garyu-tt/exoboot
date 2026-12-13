# SPDX-License-Identifier: GPL-2.0-only
"""MEAPI host tests for a stopped but rejected Profile15 runtime."""

import struct
import unittest

# Import the shared fixture first; it locates the host-side tools.
from test_meapi_linux_direct14 import completed_status, exact_snapshot
from meapi_admin import (
    Client, LD15_NATIVE_RUNTIME_SHA, LINUX_DIRECT14_PROGRESS_MAGIC,
    LINUX_DIRECT15_NATIVE_VERSION, linux_direct14_crc32c,
)


def rejected_snapshot():
    # Synthetic STOP with the phase/status observed on a full-system QEMU
    # run. This is a decoder fixture, not a hardware or emulator receipt.
    values = exact_snapshot(native=True)
    values[120] = 0x103  # CACHE_MMU_REJECTED
    values[88:95] = [
        LINUX_DIRECT14_PROGRESS_MAGIC, 2, (3 << 8) | 19, 0, 0, 0, 0,
    ]
    values[95] = linux_direct14_crc32c(values[88:95])
    return values


class NativeStopRejection(unittest.TestCase):
    def client(self, verdict, content):
        values = rejected_snapshot()
        raw = struct.pack("<137I", *values)
        status = completed_status(
            values, version=LINUX_DIRECT15_NATIVE_VERSION,
            verdict=verdict, content=content,
        )
        status = status[:64] + LD15_NATIVE_RUNTIME_SHA + status[96:]

        def exchange(packet, _seq):
            opcode = struct.unpack_from("<I", packet, 24)[0]
            if opcode == 0x21A:
                return 0, LINUX_DIRECT15_NATIVE_VERSION, 300, status
            self.assertEqual(opcode, 0x21B)
            run, offset, count = struct.unpack_from("<3I", packet, 28)
            self.assertEqual(run, 1)
            self.assertIn((offset, count), ((0, 120), (120, 17)))
            return 0, offset, count, raw[4 * offset:4 * (offset + count)]

        client = Client(exchange, b"k" * 32, 7)
        client.nonce = b"n" * 32
        return client

    def test_stopped_runtime_still_fails_acceptance(self):
        result = self.client(verdict=2, content=4).linux_direct15_native_snapshot()
        self.assertTrue(result["status"]["stop_observed"])
        self.assertFalse(result["strict_content_pass"])
        self.assertFalse(result["lifecycle_pass"])
        self.assertFalse(result["linux_boot"])
        self.assertTrue(result["progress_valid"])
        self.assertEqual(result["progress"]["phase"], 19)
        self.assertEqual(result["progress"]["runner_status"], 3)

    def test_success_claim_cannot_override_rejected_content(self):
        with self.assertRaisesRegex(ValueError, "firmware/host verdict mismatch"):
            self.client(verdict=1, content=0).linux_direct15_native_snapshot()
