import hashlib
import os
from pathlib import Path
import unittest

from renderer_report import report


KWIN = b"""KWin Support Information:
KWin version: 5.27.11
Operation Mode: Xwayland
Output backend
==============
Name: DRM
Active: true
Compositing is active
Compositing Type: OpenGL
OpenGL vendor string: Mesa
OpenGL renderer string: virgl (test)
OpenGL platform interface: EGL
Mesa version: 25.2.8
"""
EGL = b"""Wayland platform:
EGL vendor string: Mesa Project
OpenGL core profile renderer: virgl (test)
OpenGL ES profile renderer: virgl (test)
"""


class Reports(unittest.TestCase):
    def test_candidate_only(self):
        result = report(KWIN, EGL)
        self.assertTrue(result['both_report_virgl'])
        self.assertFalse(result['physical_session_verified'])
        self.assertFalse(result['hardware_acceleration_confirmed'])
        self.assertFalse(report(KWIN)['both_report_virgl'])

    def test_software_and_unrelated_paths(self):
        for value in (b'llvmpipe', b'virgl (llvmpipe)', b'NVIDIA Tegra X1', b'softpipe'):
            self.assertFalse(report(KWIN.replace(b'virgl (test)', value), EGL)['both_report_virgl'])
            self.assertFalse(report(KWIN, EGL.replace(b'virgl (test)', value, 1))['both_report_virgl'])

    def test_ambiguous_or_missing(self):
        for bad in (KWIN + KWIN, KWIN[:-1], KWIN.replace(b'Active: true', b'Active: false'),
                    KWIN + b'OpenGL renderer string: llvmpipe\n',
                    b'native-presenter open native=720x1280 renderer=NVIDIA Tegra X1\n'):
            with self.assertRaises(ValueError):
                report(bad)
        for bad in (b'X11 platform:\n'+EGL, EGL + b'OpenGL ES profile renderer: softpipe\n',
                    EGL.replace(b'Wayland', b'GBM'), b'Wayland platform:\n'):
            with self.assertRaises(ValueError):
                report(KWIN, bad)

    @unittest.skipUnless(os.getenv('P1_QEMU_LOG'), 'optional original QEMU negative control')
    def test_qemu_software(self):
        buf = Path(os.environ['P1_QEMU_LOG']).read_bytes()
        self.assertEqual(hashlib.sha256(buf).hexdigest(),
                         'a293995b4f867d48dbf70262c0a939b4b519d7fd63e2c5b5e1045f5ec7697313')
        # Isolate only the KWin support text in the pinned historical serial log.
        start = buf.index(b'KWin Support Information:')
        data = buf[start:buf.index(b'\x1b', start)]
        result = report(data)
        self.assertEqual(result['kwin']['classification'], 'software')
        self.assertEqual(result['kwin']['renderer'], 'llvmpipe (LLVM 20.1.2, 256 bits)')
        self.assertFalse(result['both_report_virgl'])


if __name__ == '__main__':
    unittest.main()
