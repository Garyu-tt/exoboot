"""Checks on the sealed private prefix and synthetic dispatch and status suffixes."""
import os
from pathlib import Path
import unittest

import verify_g04_xorg as v

BEGIN = b'G02_STATUS_BEGIN\r\n'
END = b'G02_STATUS_END\r\n'
POS = BEGIN + b'0\r\n' + v.READY + b'\r\n' + END
PROMPT = v.boot.PROMPT + v.QUERY
# An offline echo fixture, never evaluated by a shell.
ECHO = (b'Q=' + v.capture.X11.encode() + b'; echo G02_STATUS_BEGIN; /bin/busybox cat '
        b'"$Q/display.txt" "$Q/Xorg.exit" 2>/dev/null; /bin/busybox tail -n 30 "$Q/Xorg.log" '
        b'"$Q/Xorg.stderr" 2>/dev/null; if [ -s "$Q/display.txt" ] && [ ! -e "$Q/Xorg.exit" ] '
        b'&& [ -r "/proc/$(/bin/busybox cat "$Q/Xorg.pid")/stat" ]; then '
        b"printf 'G02_STATUS_%s nonce=%s\\n' READY " + v.capture.NONCE.encode() +
        b'; fi; echo G02_STATUS_END\r\n')


class Status(unittest.TestCase):
    def test_numeric_alone_is_insufficient(self):
        for body in (b'', b'1\r\n', b'0\r\n', b'0\r\n1\r\n', b'X.Org X Server\r\n'):
            self.assertFalse(v.response(BEGIN + body + END))
        self.assertTrue(v.response(POS))

    def test_incomplete_or_conflicting(self):
        cases = [POS[:-1], POS[1:], POS+POS, POS.replace(b'0\r\n', b''),
                 POS.replace(v.READY, v.READY+b'1'), POS.replace(b'0\r\n', b'65536\r\n'),
                 POS.replace(b'0\r\n', b'0\r\n1\r\n'), POS.replace(END, BEGIN+END),
                 POS.replace(END, v.READY+b'\r\n'+END), POS.replace(END, b'G03_X\r\n'+END),
                 POS.replace(b'0\r\n', b'0\r\nG02_XORG_EXIT\r\n'),
                 POS.replace(b'0\r\n', b'0\r\nG02_XORG_REFUSED\r\n')]
        for i, data in enumerate(cases):
            with self.subTest(case=i), self.assertRaises(ValueError):
                v.response(data)

    def test_echo_wrap_and_malformed_response(self):
        for i in (1, 23, 80, 234):
            self.assertEqual(v.echo(ECHO[:i]+b'\r\r\n'+ECHO[i:]+POS, 'status'), POS)
        with self.assertRaises(ValueError):
            v.echo(ECHO[1:]+POS, 'status')
        with self.assertRaises(ValueError):
            v.response(v.echo(ECHO+POS.replace(b'0\r\n', b'0\r\r\n'), 'status'))


@unittest.skipUnless(os.environ.get('G04_SEAL_SNAPSHOT'), 'private physical prefix')
class Sealed(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.root = Path(os.environ['G04_SEAL_SNAPSHOT'])
        cls.seals = (cls.root / 'serial.log').read_bytes()
        cls.dispatch = cls.seals + v.DISPATCH + b'\r\n' + PROMPT

    def test_exact_manifest_checkpoint(self):
        report = v.verify(self.root, 'manifests')
        self.assertFalse(report['supervisor_dispatched'])
        self.assertFalse(report['ready_marker'])
        self.assertFalse(report['frame_claimed'])
        with self.assertRaises(ValueError):
            v.transcript(self.seals, 'dispatch')

    @unittest.skipUnless(os.environ.get('G04_DISPATCH_SNAPSHOT'), 'private dispatch observation')
    def test_exact_dispatch_checkpoint(self):
        root = Path(os.environ['G04_DISPATCH_SNAPSHOT'])
        self.assertEqual((root/'serial.log').read_bytes(), self.dispatch)
        report = v.verify(root, 'dispatch')
        self.assertEqual(report['serial']['size'], 68375)
        self.assertTrue(report['supervisor_dispatched'])
        self.assertFalse(report['ready_marker'])
        self.assertFalse(report['authenticated_client_verified'])
        self.assertFalse(report['guest_3d_confirmed'])
        for later in ('pending', 'ready'):
            with self.assertRaises(ValueError):
                v.transcript(self.dispatch, later)

    @unittest.skipUnless(os.environ.get('G04_FIRST_STATUS'), 'private first status observation')
    def test_server_seen_before_ready(self):
        root = Path(os.environ['G04_FIRST_STATUS'])
        b = (root/'serial.log').read_bytes()
        self.assertTrue(b.startswith(self.dispatch))
        p = v.verify(root, 'pending')
        self.assertEqual(p['serial'], dict(size=71765, sha256=
            '69b8146ac13a3105a8cb6a97bf4ffe86ad3eb401764a87c9761169e5173e3b2f'))
        self.assertEqual(p['completed_polls'], 1)
        self.assertTrue(p['supervisor_dispatched'])
        self.assertFalse(p['ready_marker'])
        self.assertFalse(p['authenticated_client_verified'])
        self.assertFalse(p['frame_claimed'] or p['guest_3d_confirmed'])
        rows = v.echo(b[len(self.dispatch):], 'status').splitlines()
        selected = [b'[   560.854] (II) modeset(0): using drv /dev/dri/card0',
                    b'[   560.878] (==) modeset(0): Depth 24, (==) framebuffer bpp 32',
                    b'[   560.912] (II) Loading /usr/lib/xorg/modules/libglamoregl.so',
                    b'[   563.740] (II) Module glamoregl: vendor="X.Org Foundation"',
                    b'X.Org X Server 1.21.1.11']
        self.assertEqual([x for x in rows if x in selected], selected)
        with self.assertRaises(ValueError):
            v.transcript(b, 'ready')

    def test_corruption(self):
        for pos in (0, 66491, 66593, 67332, 67358, 67412, 68030, 68195):
            with self.subTest(pos=pos), self.assertRaises(ValueError):
                v.transcript(self.seals[:pos] + b'!' + self.seals[pos+1:], 'manifests')

    def test_no_inferred_dispatch(self):
        for extra in (b'', v.DISPATCH, b'echo '+v.DISPATCH+b'\r\n'+PROMPT,
                      v.DISPATCH+b'\r\n', v.DISPATCH+v.DISPATCH+b'\r\n'+PROMPT):
            with self.assertRaises(ValueError):
                v.transcript(self.seals + extra, 'dispatch')
        self.assertEqual(v.transcript(self.dispatch, 'dispatch'), 0)

    def test_poll_order(self):
        pending = self.dispatch + ECHO + BEGIN + END + PROMPT
        complete = pending + ECHO + POS + PROMPT
        self.assertEqual(v.transcript(pending, 'pending'), 1)
        self.assertEqual(v.transcript(complete, 'ready'), 2)
        for data in (pending, complete[:-8], complete+ECHO+POS+PROMPT, self.dispatch+POS+PROMPT,
                     self.dispatch+ECHO+PROMPT, self.dispatch+ECHO+POS+POS+PROMPT):
            with self.assertRaises(ValueError):
                v.transcript(data, 'ready')
