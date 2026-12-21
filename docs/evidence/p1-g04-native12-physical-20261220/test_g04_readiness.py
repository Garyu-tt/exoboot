"""Offline G04 checks. No serial device, process or network access."""
import os
from pathlib import Path
import unittest

import verify_g04_readiness as v


@unittest.skipUnless(os.environ.get('G04_START_SNAPSHOT'), 'private pre-help directory')
class Started(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.root = Path(os.environ['G04_START_SNAPSHOT'])
        cls.serial = (cls.root / 'serial.log').read_bytes()

    def test_device_observation_is_incomplete(self):
        result = v.verify(self.root, started_only=True)
        self.assertTrue(result['readiness_started'])
        self.assertFalse(result['readiness_complete_verified'])
        self.assertFalse(result['server_ready_claimed'])
        with self.assertRaises(ValueError):
            v.verify(self.root)

    def test_wrong_device_or_old_record(self):
        b = self.serial
        variants = [b[:55180], b[:54363], b[:54364] + b' ' + b[54365:],
                    b.replace(b'/init: OK', b'/init: NO'),
                    b.replace(b'ro=1\r\n', b'ro=0\r\n'),
                    b.replace(b'ro without journal', b'rw without journal'),
                    b.replace(v.BEGIN.encode(), b'echo ' + v.BEGIN.encode()),
                    b + v.BEGIN.encode() + b'\r\n',
                    b + b'G02_GUEST_READINESS_REFUSED reason=devices\r\n']
        for n, data in enumerate(variants):
            with self.subTest(case=n), self.assertRaises(ValueError):
                v.verify_start(data)


@unittest.skipUnless(os.environ.get('G04_HELP_SNAPSHOT'), 'private completed help directory')
class Completed(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.root = Path(os.environ['G04_HELP_SNAPSHOT'])
        cls.serial = (cls.root / 'serial.log').read_bytes()

    def test_actual_help(self):
        result = v.verify(self.root)
        self.assertTrue(result['readiness_complete_verified'])
        self.assertEqual(result['xorg_help']['stderr_bytes'], 6666)
        self.assertFalse(result['server_ready_claimed'])
        self.assertFalse(result['frame_claimed'])
        self.assertFalse(result['guest_3d_confirmed'])

    def test_corrupt_help_and_incomplete_prompt(self):
        b = self.serial
        pos = b.index(b'Xorg-help.stderr\r\n') + len(b'Xorg-help.stderr\r\n')
        variants = [b[:pos] + bytes([b[pos] ^ 1]) + b[pos+1:],
                    b.replace(v.capture.ELF_ROWS[1].encode(), v.capture.ELF_ROWS[2].encode()),
                    b.replace(b'HELP_STATUS status=0', b'HELP_STATUS status=1'),
                    b.replace(v.END.encode(), b'echo ' + v.END.encode()),
                    b.replace(v.END.encode(), v.END.encode() + b'\r\n' + v.END.encode()),
                    b + b'echo', b[:-5]]
        for n, data in enumerate(variants):
            with self.subTest(case=n), self.assertRaises(ValueError):
                v.completion(data, v.verify_start(data))
