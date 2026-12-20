"""Purely synthetic geometry controls. All arrays stay in memory."""
import contextlib
from io import StringIO
import json
import math
import os
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

import marker_source as m


LIBRARY = Path(os.environ.get('G10_XFONT', Path(__file__).resolve().parents[1]/'libXfont2.original'))
FONT_BYTES = LIBRARY.read_bytes()
FONT = m.glyphs(FONT_BYTES)
TOKEN = '012345af'*4
TEXT = 'G02 original Ubuntu Xorg / virtio_gpu  '
FULL = dict(texture=(1280, 720), crop=(0, 0, 1280, 720), flags=0)
CROP = dict(texture=(1399, 811), crop=(57, 38, 1280, 720), flags=1)


def fixture(code=2, x=57, y=52, token=TOKEN, prefix=TEXT, linear=True,
            shift=0, duplicate=False, window=(16, 32, 64), cover=None):
    """Direct floating-point sampling oracle, independent of production taps."""
    data = bytearray(b'\x11\x66\x77'*(1280*720))
    line = prefix+token
    def bit(i, j):
        i -= x
        j -= y
        if 0 <= i < len(line)*6 and 0 <= j < 13:
            return FONT[line[i//6]][j][i % 6]
        return 0

    def sample(i, j):
        if not linear:
            return bit(int(i), int(j))
        lx, ty = math.floor(i-.5), math.floor(j-.5)
        p, q = i-.5-lx, j-.5-ty
        return ((1-q)*((1-p)*bit(lx, ty)+p*bit(lx+1, ty))+
                q*((1-p)*bit(lx, ty+1)+p*bit(lx+1, ty+1)))

    sx, sy = (720/1280, 1280/720) if code < 4 else (1, 1)
    for row in range(int((y-3)*sy), int((y+16)*sy)):
        for col in range(int((x-3)*sx), int((x+430)*sx)):
            u, v = (col+.5)/sx, (row+.5)/sy
            a = sample(u, v)
            rgb = bytes(min(255, max(0, round(b+(255-b)*a)+shift)) for b in window)
            if cover and cover[0] <= u < cover[2] and cover[1] <= v < cover[3]:
                rgb = b'\x00\x00\x00'
            i, j = ((col, row), (719-col, row), (col, 1279-row),
                    (719-col, 1279-row), (row, col), (719-row, col),
                    (row, 1279-col), (719-row, 1279-col))[code]
            loc = (j*720+i)*3
            data[loc:loc+3] = rgb
            if duplicate:
                # Translate by exactly 45 guest rows so the grid phase repeats.
                loc -= 80*720*3
                data[loc:loc+3] = rgb
    return b'P6\n720 1280\n255\n'+bytes(data)


def check(ppm, nonce=TOKEN, setting=FULL, expected='wide-y'):
    return m.analyze(ppm, FONT_BYTES, nonce, **setting, expected=expected)


class Marker(unittest.TestCase):
    def test_exact_origin_and_parity(self):
        for code, name in enumerate(('upright', 'mirror_left_right', 'mirror_top_bottom',
                                    'rotate180', 'transpose', 'cw90', 'ccw90', 'anti_transpose')):
            with self.subTest(code=code):
                result = check(fixture(code=code))
                self.assertEqual(result['guest_to_native'], name)
                self.assertEqual(result['parity'], (1, -1, -1, 1, -1, 1, 1, -1)[code])
                self.assertEqual(result['text_origin'], [57, 52])
                self.assertEqual(result['matches_requested_orientation'], code == 2)
                self.assertEqual((result['cells'], result['unique_nonce_digits']), (71, 32))
                self.assertFalse(any(result[k] for k in ('physical_panel_confirmed',
                    'guest_3d_confirmed', 'interval_verified')))
        result = check(fixture(code=0), expected='wide')
        self.assertEqual(result['result'], 'matched')

    def test_rgb_and_limits(self):
        for x, y, shift in [(40, 40, -3), (136, 169, 3), (55, 55, 0), (64, 45, 0)]:
            r = check(fixture(x=x, y=y, shift=shift, token=m.HEX*2), nonce=m.HEX*2)
            self.assertEqual(r['result'], 'matched')
            self.assertEqual(r['text_origin'], [x, y])
            self.assertAlmostEqual(r['projected_centers_xy'][0][0], (x+.5)*9/16)
            self.assertAlmostEqual(r['projected_centers_xy'][0][1], 1280-(y+.5)*16/9)
        self.assertFalse(check(fixture(shift=4))['marker_verified'])
        self.assertFalse(check(fixture(x=137))['marker_verified'])
        self.assertFalse(check(fixture(y=170))['marker_verified'])

    def test_filter_and_origin_independence(self):
        a = fixture()
        b = fixture(linear=False)
        self.assertEqual(check(b, setting=CROP)['result'], 'matched')
        self.assertEqual(check(b, setting=CROP)['logical_storage_indices'][0], [114, 720])
        self.assertEqual(check(a, setting=dict(FULL, flags=1))['logical_storage_indices'][0],
                         [57, 667])
        self.assertEqual(check(a)['logical_storage_indices'][0], [57, 52])
        self.assertFalse(check(a, setting=CROP)['marker_verified'])
        self.assertFalse(check(b)['marker_verified'])
        self.assertTrue(check(b, setting=dict(CROP, crop=(0, 0, 1280, 720)))['marker_verified'])

    def test_reject_incomplete_and_duplicate(self):
        for frame in (fixture(token=''), fixture(token=TOKEN[:-1]),
                      fixture(cover=(58, 52, 69, 64)), fixture(cover=(357, 52, 361, 64)),
                      fixture(window=(0, 0, 0)), fixture(prefix='X'+TEXT[1:]),
                      m.P6+bytes((16, 32, 64))*921600,
                      m.P6+(b'\xff'*3+b'\x10\x20\x40')*460800):
            self.assertFalse(check(frame)['marker_verified'])
        self.assertEqual(check(fixture(duplicate=True))['result'], 'multiple_prefixes')

    def test_wrong_nonce_and_true_alias(self):
        frame = fixture(token=TOKEN[:-1]+'1')
        self.assertEqual(check(frame)['result'], 'wrong_nonce')
        token = '6'+TOKEN[1:]
        other = '8'+TOKEN[1:]
        frame = fixture(x=55, token=token, linear=False)
        self.assertEqual(frame, fixture(x=55, token=other, linear=False))
        for n in (token, other):
            self.assertEqual(check(frame, n, CROP)['result'], 'ambiguous_nonce')
        self.assertEqual(check(fixture(x=55, token=token), other)['result'], 'wrong_nonce')

    def test_all_hex_separations(self):
        # Compare every unordered pair under each of the 16 x 9 phases.
        for mode, expected in [('linear', (29, 0)), ('nearest', (239, 198))]:
            gap, collisions = 256, 0
            for x in range(16):
                for y in range(9):
                    red = [[rgb[0] for _, _, rgb in m.raster(FONT[c], mode, x, y)]
                           for c in m.HEX]
                    for i, current in enumerate(red):
                        for other in red[:i]:
                            distance = max(abs(a-b) for a, b in zip(current, other))
                            if distance:
                                gap = min(gap, distance)
                            else:
                                collisions += 1
            self.assertEqual((gap, collisions), expected)
            self.assertGreater(gap, 2*m.TOL)

    def test_bad_inputs(self):
        ppm = fixture()
        for n in ('', '1'*31, '0'*33, 'F'*32, TOKEN+'\n'):
            with self.assertRaises(ValueError):
                check(ppm, n)
        for field in (dict(flags=2), dict(flags=False), dict(crop=(1, 0, 1280, 720)),
                      dict(crop=(-1, 0, 1280, 720)), dict(crop=(0, 0, 1279, 720)),
                      dict(texture=(1280, 16385)), dict(texture=(720, 1280))):
            with self.assertRaises(ValueError):
                check(ppm, setting=dict(FULL, **field))
        for body in (ppm[:-1], b'Q'+ppm[1:], ppm+b'\x00'):
            with self.assertRaises(ValueError):
                check(body)
        with self.assertRaises(ValueError):
            m.analyze(ppm, FONT_BYTES[:-1], TOKEN, **FULL)

    def test_cli_status_and_frame_digest(self):
        for code, digest_ok, status in [(2, True, 0), (0, True, 3), (2, False, 2)]:
            frame = fixture(code=code)
            argv = ['checker', 'synthetic', 'font', '--nonce', TOKEN, '--flags', '1',
                    '--crop', '0', '0', '1280', '720', '--texture', '1280', '720',
                    '--ppm-sha256', m.sha(frame) if digest_ok else '0'*64]
            output = StringIO()
            with patch.object(sys, 'argv', argv), patch.object(m, 'read',
                    side_effect=[frame, FONT_BYTES]), contextlib.redirect_stdout(output):
                self.assertEqual(m.main(), status)
            self.assertEqual(json.loads(output.getvalue())['marker_verified'], digest_ok)
            self.assertNotIn(TOKEN, output.getvalue())


if __name__ == '__main__':
    unittest.main()
