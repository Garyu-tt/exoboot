#!/usr/bin/env python3
"""Offline fixtures only. No HTTP, serial or target access."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

SCRIPT = Path(__file__).with_name("export_g03_capture_once.sh")
BOOT = "6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6"
NONCE = "07bb8ffa632a4356a37262f90aea9920"


class TestExport(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        d = self.d = Path(tmp.name).resolve()
        s = self.s = d / "sample-g03"
        h = self.h = d / "live-http-01"
        a = self.a = s / "capture-request-01"
        c = self.c = s / "capture-01"
        for path in (s, h, a, c):
            path.mkdir(mode=0o700)
        for path, content in (
            (d/"boot", BOOT), (s/"host-boot-id", BOOT), (s/"start.utc", "2026-12-19T21:35:29Z"),
            (s/"runner-pid", "24731"), (h/"server.pid", "24800"), (h/"httpd.conf", "A:172.31.0.1\nD:*"),
            (d/"server", "24800 " + "x "*20 + "16900642"),
            (s/"runner-start.stat", "24731 " + "x "*20 + "16894479"),
            (a/"request.txt", f"nonce={NONCE}\npid=24731\nstarttime=16894479\nsignal=SIGUSR2"),
            (a/"signal-status.txt", "0"), (a/"preclient-producer.txt", "352"),
            (c/"frame.json", '{"schema":"p1-composed-resource-capture-v1","kind":"resource","frame":355}'),
            (s/"runner.log", "native-presenter capture=complete frame=355"),
            (s/"serial.log", f"G02_XORG_CLIENT_DISPATCHED nonce={NONCE} display=:1 authenticated_xdpyinfo=0 records=/demo"),
            (a/"owner.before.cmdline", "never export"), (s/"client.auth", "never export"),
        ):
            path.write_text(content+"\n")
        (c/"frame.ppm").write_bytes(b"P6\n720 1280\n255\n" + bytes(2764800))
        self.start = set(h.iterdir())
        busy = os.environ.get("TEST_BUSYBOX", "/usr/bin/env")
        uid = str(os.getuid())
        code = SCRIPT.read_text().replace("B=/p0/busybox", 'B="$1"; shift')
        code = code.replace("D=/run/p0/p1-stock-gpu-g03-01", 'D="$1"; shift')
        code = code.replace("/proc/24800/stat", "$D/server").replace("/proc/sys/kernel/random/boot_id", "$D/boot")
        code = code.replace(" = 0:700 ", f" = {uid}:700 ").replace(" = 0:1 ", f" = {uid}:1 ")
        self.cmd = [busy, "sh", "-c", code, "test", busy, str(d), "COMPLETED_G03_ONLY"]

    def invoke(self, expected):
        p = subprocess.run(self.cmd, capture_output=True, timeout=30)
        self.assertEqual(p.returncode, expected, p.stderr)
        return p.stdout

    def refuse(self):
        self.invoke(2)
        self.assertEqual(self.start, set(self.h.iterdir()))
        self.assertFalse((self.s/"capture-export-once").exists())

    def test_exact_five_and_no_replay(self):
        self.assertIn(b"G03_EXPORT_LINKED_5", self.invoke(0))
        files = {"frame.json": self.c/"frame.json", "frame.ppm": self.c/"frame.ppm",
                 "capture-request.txt": self.a/"request.txt", "capture-status.txt": self.a/"signal-status.txt",
                 "preclient-producer.txt": self.a/"preclient-producer.txt"}
        self.assertEqual(set(files), {p.name for p in set(self.h.iterdir())-self.start})
        for dest, src in files.items():
            self.assertTrue(src.samefile(self.h/dest))
            self.assertFalse((self.h/dest).is_symlink())
        self.invoke(2)

    def test_stale(self):
        (self.d/"server").write_text("24800 " + "x "*20 + "16900643\n")
        self.refuse()

    def test_acl(self):
        (self.h/"httpd.conf").write_text("A:172.31.0.3\nD:*\n")
        self.refuse()

    def test_no_client(self):
        (self.s/"serial.log").write_text("echo G02_XORG_CLIENT_DISPATCHED\n")
        self.refuse()

    def test_wrong_signal(self):
        (self.a/"signal-status.txt").write_text("1\n")
        self.refuse()

    def test_truncated(self):
        (self.c/"frame.ppm").write_bytes(b"P6\n720 1280\n255\n")
        self.refuse()

    def test_dangling_dest(self):
        dest = self.h/"frame.ppm"
        dest.symlink_to(self.d/"absent")
        self.start.add(dest)
        self.refuse()
        self.assertTrue(dest.is_symlink())

    def test_link_source(self):
        (self.a/"request.txt").rename(self.a/"copy")
        (self.a/"request.txt").symlink_to(self.a/"copy")
        self.refuse()

    def test_wrong_nonce(self):
        req = self.a/"request.txt"
        req.write_text(req.read_text().replace(NONCE, "0"*32))
        self.refuse()


if __name__ == "__main__":
    unittest.main()
