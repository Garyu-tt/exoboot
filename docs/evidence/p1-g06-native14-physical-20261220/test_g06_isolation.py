"""Refusal checks for cross-run mixups, no hardware or network calls."""
import unittest
from unittest.mock import patch

import collect_g06_capture as capture
import g06_binding as b
import g06_fixtures as fixtures
import g06_templates as templates
import make_g06 as guest
import make_g06_sender as sender
from test_collect_g06_capture import PINS, SERIAL, HELP_SHA
from test_g06_sender import ARGS, CPIO, INPUT
import test_g06_sender as phases


class Isolation(unittest.TestCase):
    def test_exact_arguments_from_original_profile(self):
        raw = fixtures.argv()
        self.assertEqual(len(raw), 773)
        self.assertEqual(b.sha(raw), b.ARGV)
        argv = raw[:-1].split(b'\0')
        self.assertEqual(argv[4], b.RUNTIME.encode())
        self.assertEqual(argv[7], b'1280')
        self.assertIn(b'--gpu-output=720x1280:90', argv)
        self.assertNotIn(b'--guest-input', argv)
        self.assertNotEqual(b.NONCE, b.PREVIOUS_NONCE)

    def test_phase_refuses_foreign_messages(self):
        gate = phases.Sender()
        for row in ('G05_XORG_SEALED', 'G04_XORG_SEALED', 'G04_XORG_REFUSED', 'G03_CARD_RESUME',
                    '/run/g04/readiness.sh: OK'):
            self.assertFalse(gate.allowed('clients', INPUT + [row]))
        self.assertFalse(gate.allowed('clients', [x.replace(b.NONCE, b.PREVIOUS_NONCE) for x in INPUT]))

    def test_output_is_g06_only(self):
        scripts = b.render(PINS)
        scripts['sender'] = sender.render(CPIO, *ARGS)
        for name, script in scripts.items():
            for value in (b.PREVIOUS_NONCE, 'sample-g05', 'native13-physical', 'sample-g04', 'native12-physical', '/run/g04/',
                          'G04_XORG_SEALED', *b.OLD):
                self.assertNotIn(value.encode('ascii'), script, name)
            if name != 'binding.json':
                self.assertIn(b.NONCE.encode(), script)
                self.assertIn(b.RUNTIME.encode(), script)
                self.assertIn(b.ARGV.encode(), script)
                self.assertIn(b'sample-g06', script)
        self.assertEqual(scripts['sender'].count(b'exec 3>"$S/input"'), 1)
        self.assertIn(b'F=$D/guest-controls-01', scripts['sender'])
        self.assertEqual(guest.N, b.NONCE)
        self.assertEqual(guest.T, '/run/g06')
        self.assertEqual(capture.FIXTURE, 'fefe3f0326dd25d039414c1ab922d3ee')

    def test_mixed_serial(self):
        with patch.object(capture, 'HELP_STDERR', HELP_SHA):
            capture.guest_evidence(SERIAL)
            for raw in (SERIAL+b'G06_XORG_REFUSED stale\n',
                        SERIAL+b'01a2919ac856721f83df2f18f8c90e9c\n',
                        SERIAL+b'G05_XORG_SEALED\n',
                        SERIAL.replace(b.NONCE.encode(), b.PREVIOUS_NONCE.encode()),
                        SERIAL + b'G04_XORG_SEALED\n', SERIAL + b'/run/g04/xorg.sh: OK\n',
                        SERIAL.replace(b'G06_XORG_SEALED', b'G04_XORG_SEALED'),
                        SERIAL.replace(b'/run/g06/', b'/run/g04/')):
                with self.assertRaises(ValueError):
                    capture.guest_evidence(raw)

    def test_old_owners_and_artifacts(self):
        for index, value in [(2, 18172235), (3, '2026-12-20T03:45:22Z'),
                             (6, b.sha(b'wrong-argv'))]:
            wrong = ARGS.copy()
            wrong[index] = value
            with self.assertRaises(ValueError):
                sender.render(CPIO, *wrong)
        for seal in b.OLD:
            for index in (4, 5, 6):
                wrong = ARGS.copy()
                wrong[index] = seal
                with self.assertRaises(ValueError):
                    sender.render(CPIO, *wrong)
        for key, value in [('start_utc', '2026-12-20T03:45:22Z'), ('http_port', 26412),
                           ('argv_nul_sha256', b.sha(b'wrong-argv')), ('runner_starttime', 18172235)]:
            with self.assertRaises(ValueError):
                b.render(dict(PINS, **{key: value}))

    def test_unsealed_prior_fragments(self):
        forbidden = {'N', 'T', 'SUCCESS', 'NONCE', 'binding', 'guest_evidence',
                     'validate_g04', 'collect', 'render', 'payloads', 'build', 'main'}
        for helper in (guest.original_files, guest.fast, guest.seals, capture.validate_frame):
            self.assertFalse(forbidden.intersection(helper.__globals__))
        for name in ('capture_guards.sh.in', 'request_g04_capture_once.sh.in', 'export_g04_capture_once.sh.in'):
            with patch.dict(templates.PINS, {name: '0' * 64}), self.assertRaises(ValueError):
                b.render(PINS)
        with patch.dict(templates.PINS, {'make_g04.py': '0' * 64}), self.assertRaises(ValueError):
            guest._helpers()
        with patch.dict(templates.PINS, {'collect_g04_capture.py': '0' * 64}), self.assertRaises(ValueError):
            capture._frame_checks()


if __name__ == '__main__':
    unittest.main()
