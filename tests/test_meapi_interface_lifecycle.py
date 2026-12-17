# SPDX-License-Identifier: GPL-2.0-only
"""Synthetic compatibility checks at the existing KVM owner boundary.

No USB backend is imported or opened. The real management Client signs against
an in-memory exchange; the capture function receives a synthetic framebuffer.
"""
import hmac
import queue
import struct
import sys
import threading
import time
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools/exoboot"))
from meapi_admin import Client, CommandRejected
from meapi_http import GatewayView, PPM_HEADER, WIDTH, HEIGHT
from meapi_interface import ABI, OPCODE, PROBE, SNAPSHOT, InterfaceUnavailable
from meapi_kvm import capture_loop
from meapi_reconnect import SessionState
from test_meapi_interface import probe_reply, reply


class StopAfterFrame:
    def __init__(self):
        self.done = False

    def is_set(self):
        return self.done

    def wait(self, seconds):
        # capture_loop reaches its pacing wait only after publishing one frame.
        self.done = True


class InterfaceLifecycle(unittest.TestCase):
    frame = PPM_HEADER + b"\x21\x34\x55" * (WIDTH * HEIGHT)

    def setUp(self):
        self.view = GatewayView()
        self.state = SessionState(queue.Queue(8), queue.Queue(1), None, None, self.view)
        self.state.reset()
        self.calls = []
        self.threads = []
        self.probe = "supported"
        self.owner_thread = threading.get_ident()

    def tearDown(self):
        self.state.reset()
        for thread in self.threads:
            thread.join(.5)
            self.assertFalse(thread.is_alive(), "synthetic HTTP submitter did not stop")

    def client(self):
        key, nonce, generation = b"k" * 32, b"n" * 32, 7

        def exchange(packet, sequence):
            size = struct.unpack_from("<I", packet, 16)[0]
            signed = packet[24:24 + size]
            body = signed[:-32]
            self.assertEqual(signed[-32:], hmac.digest(
                key, nonce + struct.pack("<II", generation, sequence) + body, "sha256"))
            opcode = struct.unpack_from("<I", body)[0]
            command = struct.unpack_from("<I", body, 4)[0] if opcode == OPCODE else None
            self.calls.append((opcode, command, sequence, threading.get_ident()))
            if opcode == 0x208:  # Existing authenticated INFO response.
                return 0, 48, 0, struct.pack("<2I", 0, 0)
            self.assertEqual(opcode, OPCODE)
            if command == PROBE:
                if self.probe == "unsupported":
                    return 3, 0, 0, b""  # Existing link BAD_REQUEST: no extension.
                if type(self.probe) is int:
                    return self.probe, 0, 0, b""
                if self.probe == "transport-loss":
                    raise TimeoutError("synthetic link timeout")
                data = b"invalid" if self.probe == "malformed" else probe_reply()
            else:
                # A well-formed synthetic owner rejection; no fake successful
                # hardware state or write is needed to exercise queue delivery.
                data = reply(command, 7)
            return 0, ABI, len(data), data

        client = Client(exchange, key, generation)
        client.nonce = nonce
        # This fixture supplies only the INFO/interface management owner.
        # Existing telemetry tests cover that separate optional reader; do not
        # fabricate telemetry values or dispatch unrelated commands here.
        client.telemetry_snapshot = None
        return client

    def run_frame(self, client, during_capture=None):
        def grab(exchange, between, report, **kwargs):
            if during_capture:
                during_capture(between)
            else:
                between()
            report(123)
            return self.frame

        capture_loop(client, StopAfterFrame(), self.state.commands, self.state.frames,
                     lambda message: None, clock=lambda: 1.0, grab=grab, session=self.state)

    def assert_live_frame_without_interface(self):
        status = self.view.status()
        self.assertTrue(status["connected"])
        self.assertTrue(status["frame_available"])
        self.assertFalse(status["capabilities"]["interface"])
        self.assertEqual(self.state.frames.get_nowait()[1], self.frame)

    def test_unsupported_probe_preserves_existing_authenticated_kvm(self):
        self.probe = "unsupported"
        client = self.client()
        self.run_frame(client)
        self.assert_live_frame_without_interface()
        self.assertEqual([(op, command) for op, command, _, _ in self.calls],
                         [(0x208, None), (OPCODE, PROBE)])
        self.assertFalse(client.failed)
        self.assertFalse(client._interface_ready)
        self.assertEqual(client.info(), (48, 0, 0, 0))
        self.assertEqual(self.calls[-1][:3], (0x208, None, 3))

    def test_malformed_optional_probe_does_not_destroy_the_capture_loop(self):
        self.probe = "malformed"
        client = self.client()
        self.run_frame(client)
        self.assert_live_frame_without_interface()
        self.assertEqual(len(self.calls), 2)  # No second PROBE or automatic replay.
        self.assertEqual(client.info(), (48, 0, 0, 0))
        self.assertEqual(self.calls[-1][:3], (0x208, None, 3))

    def test_denied_probe_is_a_consumed_optional_request(self):
        self.probe = 2  # ML_DENIED, after queue admission.
        client = self.client()
        self.run_frame(client)
        self.assert_live_frame_without_interface()
        self.assertFalse(client.failed)
        self.assertEqual([sequence for _, _, sequence, _ in self.calls], [1, 2])
        self.assertEqual(client.info(), (48, 0, 0, 0))
        self.assertEqual(self.calls[-1][:3], (0x208, None, 3))

    def test_full_or_unknown_probe_retires_client_instead_of_advancing_kvm(self):
        for status in (1, 4):
            with self.subTest(status=status):
                self.state.reset()
                self.calls.clear()
                self.probe = status
                client = self.client()
                with self.assertRaises(CommandRejected) as error:
                    self.run_frame(client)
                self.assertEqual(error.exception.status, status)
                self.assertTrue(client.failed)
                self.assertFalse(client._interface_ready)
                self.assertFalse(self.view.status()["capabilities"]["interface"])
                self.assertTrue(self.state.frames.empty())
                with self.assertRaises(RuntimeError):
                    client.info()
                self.assertEqual(len(self.calls), 2)  # No replay or later KVM call.

    def test_demo_without_interface_method_never_advertises_support(self):
        class DemoClient:
            def info(self):
                return 48, 0, 0, False

        self.view.demo = True
        self.run_frame(DemoClient())
        self.assert_live_frame_without_interface()
        self.assertEqual(self.calls, [])
        self.assertEqual(self.view.status()["source"], "demo")

    def test_transport_failure_still_uses_the_existing_reconnect_boundary(self):
        self.probe = "transport-loss"
        with self.assertRaises(TimeoutError):
            self.run_frame(self.client())
        # A lost transfer cannot safely be hidden from the existing worker's
        # reconnect policy. It is never replayed by the optional interface.
        self.assertEqual(len(self.calls), 2)
        self.assertFalse(self.view.status()["capabilities"]["interface"])
        self.assertTrue(self.state.frames.empty())

    def test_http_delivery_is_serviced_between_chunks_by_the_same_client(self):
        outcome = {}
        body = struct.pack("<3I", OPCODE, SNAPSHOT, ABI)

        def during_capture(between):
            self.assertTrue(self.view.status()["capabilities"]["interface"])

            def submit():
                try:
                    outcome["receipt"] = self.state.interface.transact(
                        body, expected_epoch=self.state.epoch)
                except Exception as error:
                    outcome["error"] = error

            thread = threading.Thread(target=submit)
            self.threads.append(thread)
            thread.start()
            deadline = time.monotonic() + .5
            while True:
                with self.state.interface.lock:
                    queued = any(delivery.state == "queued"
                                 for delivery in self.state.interface.pending)
                if queued:
                    break
                if outcome or time.monotonic() >= deadline:
                    self.fail("synthetic interface request was not admitted")
                time.sleep(.001)
            between()
            thread.join(.5)
            self.assertFalse(thread.is_alive())

        self.run_frame(self.client(), during_capture)
        self.assertEqual(outcome, {"receipt": (self.state.epoch, reply(SNAPSHOT, 7))})
        self.assertEqual([(op, command) for op, command, _, _ in self.calls],
                         [(0x208, None), (OPCODE, PROBE), (OPCODE, SNAPSHOT)])
        self.assertEqual([sequence for _, _, sequence, _ in self.calls], [1, 2, 3])
        self.assertEqual({thread for _, _, _, thread in self.calls}, {self.owner_thread})
        self.assertTrue(self.view.status()["frame_available"])
        old_epoch = self.state.epoch
        self.state.reset()
        self.assertGreater(self.state.epoch, old_epoch)
        self.assertFalse(self.view.status()["capabilities"]["interface"])
        with self.assertRaises(InterfaceUnavailable):
            self.state.interface.transact(body, expected_epoch=old_epoch)
        self.assertEqual(len(self.calls), 3)


if __name__ == "__main__":
    unittest.main()
