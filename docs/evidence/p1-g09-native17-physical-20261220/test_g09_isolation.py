"""Refusal checks for cross-run mixups, no hardware or network calls."""
import unittest
import subprocess
from unittest.mock import patch

import collect_g09_capture as capture
import g09_binding as b
import g09_fixtures as fixtures
import g09_templates as templates
import make_g09 as guest
import make_g09_sender as sender
from test_collect_g09_capture import PINS, SERIAL, HELP_SHA
from test_g09_sender import ARGS, CPIO, INPUT
import test_g09_sender as phases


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
        for row in ('G08_XORG_SEALED', 'G08_XORG_REFUSED', '/run/g08/xorg.sh: OK',
                    'G07_XORG_SEALED', 'G07_XORG_REFUSED', '/run/g07/xorg.sh: OK',
                    'G06_XORG_SEALED', 'G06_XORG_REFUSED', '/run/g06/xorg.sh: OK',
                    'G05_XORG_SEALED', 'G04_XORG_SEALED', 'G04_XORG_REFUSED', 'G03_CARD_RESUME',
                    '/run/g04/readiness.sh: OK'):
            self.assertFalse(gate.allowed('clients', INPUT + [row]))
        self.assertFalse(gate.allowed('clients', [x.replace(b.NONCE, b.PREVIOUS_NONCE) for x in INPUT]))

    def test_output_is_g09_only(self):
        scripts = b.render(PINS)
        scripts['sender'] = sender.render(CPIO, *ARGS)
        for name, script in scripts.items():
            for value in (*b.STALE_NONCES, 'sample-g08', 'native16-physical', '/run/g08/',
                          'sample-g07', 'native15-physical', '/run/g07/',
                          'sample-g06', 'native14-physical', '/run/g06/', 'sample-g05', 'native13-physical', 'sample-g04', 'native12-physical', '/run/g04/',
                          'G04_XORG_SEALED', *b.OLD):
                self.assertNotIn(value.encode('ascii'), script, name)
            if name != 'binding.json':
                self.assertIn(b.NONCE.encode(), script)
                self.assertIn(b.RUNTIME.encode(), script)
                self.assertIn(b.ARGV.encode(), script)
                self.assertIn(b'sample-g09', script)
        self.assertEqual(scripts['sender'].count(b'exec 3>"$S/input"'), 1)
        self.assertIn(b'F=$D/guest-controls-01', scripts['sender'])
        self.assertEqual(guest.N, b.NONCE)
        self.assertEqual(guest.T, '/run/g09')
        self.assertEqual(capture.FIXTURE, 'fefe3f0326dd25d039414c1ab922d3ee')

    def test_mixed_serial(self):
        with patch.object(capture, 'HELP_STDERR', HELP_SHA):
            capture.guest_evidence(SERIAL)
            for raw in (SERIAL+b'G09_XORG_REFUSED stale\n',
                        SERIAL+b'01a2919ac856721f83df2f18f8c90e9c\n',
                        SERIAL+b'G08_XORG_SEALED\n', SERIAL+b'/run/g08/readiness.sh: OK\n',
                        SERIAL+b'G07_XORG_SEALED\n', SERIAL+b'/run/g07/readiness.sh: OK\n',
                        SERIAL+b'G06_XORG_SEALED\n', SERIAL+b'/run/g06/readiness.sh: OK\n',
                        SERIAL+b'G06_XORG_REFUSED stale\n',
                        SERIAL+b'G05_XORG_SEALED\n',
                        SERIAL.replace(b.NONCE.encode(), b.PREVIOUS_NONCE.encode()),
                        SERIAL + b'G04_XORG_SEALED\n', SERIAL + b'/run/g04/xorg.sh: OK\n',
                        SERIAL.replace(b'G09_XORG_SEALED', b'G04_XORG_SEALED'),
                        SERIAL.replace(b'/run/g09/', b'/run/g04/')):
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

    def test_previous_owners_cannot_be_reused(self):
        for pid in (5753,6359,6366,17631,19716,20418,20425,20483,24200,24731,24738,31336,32224,32231,32286,13241,14339,14346,14402):
            for key in ('runner_pid', 'server_pid'):
                with self.assertRaises(ValueError):
                    b.checked(dict(PINS, **{key:pid}))
            for index in (0, 1):
                bad = ARGS.copy()
                bad[index] = pid
                with self.assertRaises(ValueError):
                    sender.render(CPIO, *bad)
        for key, value in (('runner_starttime',23062311), ('http_port',26416),
                           ('start_utc','2026-12-20T18:49:37Z')):
            with self.assertRaises(ValueError):
                b.checked(dict(PINS, **{key:value}))
        b.checked(dict(PINS, runner_starttime=23062312, start_utc='2026-12-20T18:49:38Z'))

    def test_status_exact_original_guest_body(self):
        # Extract the pinned status assignment only. Its value is printed, never executed.
        source = sender.G03.read_bytes()
        self.assertEqual(guest.digest(source), sender.OLD)
        assignments = [r for r in source.decode('ascii').splitlines() if r.startswith('    payload="Q=')]
        self.assertEqual(len(assignments), 1)
        harness = 'NONCE=$1; ' + assignments[0] + '; printf "%s\\n" "$payload"'
        status = subprocess.run([phases.LD, phases.BB, 'sh', '-c', harness, 'test', b.NONCE],
                                capture_output=True, check=True, timeout=5).stdout
        self.assertEqual(status, guest.build(CPIO)['status.txt'].encode('ascii'))
        self.assertEqual((len(status), guest.digest(status)), b.STATUS)
        with patch.object(b, 'STATUS', (420, '0'*64)), self.assertRaises(ValueError):
            sender.render(CPIO, *ARGS)

    def test_prior_payload_seals_rejected(self):
        old = 'b537c896bb290bd3b2d07b0f86fc339a146e5399dbec3b6f5c3559c704ce8714'
        with patch.dict(b.PAYLOADS, {'readiness':old}), self.assertRaises(ValueError):
            sender.render(CPIO, *ARGS)
        with patch.object(capture, 'HELP_STDERR', HELP_SHA):
            for nonce in b.STALE_NONCES:
                with self.assertRaises(ValueError):
                    capture.guest_evidence(SERIAL + nonce.encode('ascii') + b'\n')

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
