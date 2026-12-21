"""Offline tests only. All synthetic arrays stay in test process memory."""
import os
from pathlib import Path
import unittest

import panel_geometry as m


def fixture_font():
    # Distinct artificial glyph bits for testing without a stock image.
    return {c: [bytes((ord(c) >> ((x+y) % 7)) & 1 for x in range(6))
                for y in range(13)] for c in set(m.XMSG)}


def marker(font, index=0, text=m.XMSG, duplicate=False):
    buf = bytearray(b'\x10\x20\x40' * 921600)
    for y, row in enumerate(m.text_rows(font, text), 52):
        for x, bit in enumerate(row, 57):
            if bit:
                # Direct expected portrait coordinates, independent of native_index.
                for ty in ((y, y+20) if duplicate else (y,)):
                    col, line = ((719-ty, x), (719-ty, 1279-x),
                                 (ty, x), (ty, 1279-x))[index]
                    pos = (720*line+col)*3
                    buf[pos:pos+3] = b'\xff'*3
    return buf


class Geometry(unittest.TestCase):
    def test_extract(self):
        self.assertEqual(m.ppm(b'P6\n1 1\n255\nabc'), (1, 1, b'abc'))
        for data in (b'P6\n0 0\n255\n', b'P6\n1 1\n255\nab', b'P6\n1 1\n255\nabcd'):
            with self.assertRaises(ValueError):
                m.ppm(data)
        for g01 in (False, True):
            with self.assertRaises(ValueError):
                m.glyphs(b'not a font source', g01)

    def test_native_transforms(self):
        font = fixture_font()
        for index in range(4):
            i, _, info = m.x_check(marker(font, index), font)
            self.assertEqual(i, index)
            self.assertEqual(info['text_origin'], [57, 52])

    def test_wrong_nonce_and_duplicate(self):
        font = fixture_font()
        for data in (marker(font, text=m.XMSG[:-1]+'2'), marker(font, duplicate=True),
                     bytes(2764800)):
            with self.assertRaises(ValueError):
                m.x_check(data, font)

    def test_projection(self):
        corners = [51, 60, 1472, 95, 1553, 953, 23, 928]
        project = m.projector(1600, 1000, corners)
        for i, uv in enumerate(((0, 0), (1, 0), (1, 1), (0, 1))):
            x, y = project(*uv)
            self.assertAlmostEqual(x, corners[2*i])
            self.assertAlmostEqual(y, corners[2*i+1])
        for bad in ([0]*8, [-1]+corners[1:], [0, 0, 1, 2, 2, 0, 0, 2]):
            with self.assertRaises(ValueError):
                m.projector(1600, 1000, bad)

    def test_normalized_composition(self):
        # An asymmetric point distinguishes every normalized mapping.
        u, v = 0.125, 0.625
        expected = [(u, v), (1-u, v), (u, 1-v), (1-u, 1-v),
                    (v, u), (1-v, u), (v, 1-u), (1-v, 1-u)]
        for i in range(8):
            self.assertEqual(m.unit_map(i, u, v), expected[i])
            for j in range(8):
                self.assertEqual(expected[m.compose(i, j)], m.unit_map(j, *expected[i]))

    def test_photo_candidates_and_rejections(self):
        # Affine skew x' = x + y/8 + 5. Sampled off-center, with exposure noise.
        corners = [5, 0, 2565, 0, 2745, 1440, 185, 1440]
        rows = [(57, y, bits, True, 234)
                for y, bits in enumerate(m.text_rows(fixture_font(), m.XMSG), 52)]
        for expected in [*range(8), 'blank', 'duplicate', 'missing_nonce']:
            photo = bytearray(b'\x31\x31\x31' * (2750*1440))
            for x0, y, bits, _, start in rows:
                for j, bit in enumerate(bits):
                    if not bit or expected == 'blank' or (expected == 'missing_nonce' and j >= start):
                        continue
                    orientations = [expected] if isinstance(expected, int) else [0]
                    if expected == 'duplicate':
                        orientations.append(7)
                    for code in orientations:
                        u, v = (x0+j+.5)/1280, (y+.5)/720
                        a, b = [(u, v), (1-u, v), (u, 1-v), (1-u, 1-v),
                                (v, u), (1-v, u), (v, 1-u), (1-v, 1-u)][code]
                        x, z = int(2560*a+180*b+5), int(1440*b)
                        p = 3*(z*2750+x)
                        photo[p:p+3] = bytes([170+(x*z)%59])*3
            result = m.compare((2750, 1440, photo), corners, rows, 2)
            self.assertEqual(len(result['scores']), 8)
            if isinstance(expected, int):
                self.assertEqual(result['guest_to_panel'], m.PANEL[expected])
                self.assertEqual(result['native_to_panel'], m.PANEL[expected ^ 4])
            else:
                self.assertEqual(result['result'], 'inconclusive')
                self.assertIsNone(result['guest_to_portrait_dpad_at_top'])
                self.assertIsNone(result['native_to_panel'])
                self.assertIsNone(result['guest_axis_scales'])

    def test_portrait_with_dpad_at_top(self):
        self.check_portrait(fixture_font())

    def check_portrait(self, font):
        # Synthetic analogue of the G03 photograph. The camera sees (u, 1-v)
        # over a portrait LCD. Handheld top left lies at camera top right.
        # Inverse sampling compresses guest columns into 864 horizontal samples.
        rows = [(57, y, bits, True, 234)
                for y, bits in enumerate(m.text_rows(font, m.XMSG), 52)]
        photo = bytearray(b'\x31' * (960*1640*3))
        for z in range(1536):
            j = 719-int((z+.5)*720/1536)-52
            if not 0 <= j < len(rows):
                continue
            bits = rows[j][2]
            for x in range(864):
                i = int((x+.5)*1280/864)-57
                if 0 <= i < len(bits) and bits[i]:
                    pos = 3*((z+46)*960+x+40)
                    photo[pos:pos+3] = b'\xf1'*3
        corners = [904, 46, 904, 1582, 40, 1582, 40, 46]
        result = m.compare((960, 1640, photo), corners, rows, 0)
        self.assertEqual(result['guest_to_panel'], 'anti_transpose')
        self.assertEqual(result['native_to_panel'], 'mirror_top_bottom')
        self.assertEqual(result['guest_to_portrait_dpad_at_top'], 'mirror_top_bottom')
        self.assertEqual(result['native_to_portrait_dpad_at_top'], 'transpose')
        self.assertEqual(result['guest_axis_scales'], [0.5625, 1280/720])

    @unittest.skipUnless(os.getenv('P1_XFONT'), 'optional original libXfont2')
    def test_stock_pcf_synthetic_mask(self):
        font = m.glyphs(Path(os.environ['P1_XFONT']).read_bytes(), False)
        self.assertEqual(sum(map(sum, m.text_rows(font, m.XMSG))), 991)
        self.assertEqual(m.x_check(marker(font), font)[0], 0)
        self.check_portrait(font)
        with self.assertRaises(ValueError):
            m.x_check(marker(font, text=m.XMSG[:-1]+'2'), font)

    @unittest.skipUnless(os.getenv('P1_ROOT'), 'optional archived G01 capture and Ubuntu ELF')
    def test_archived_g01(self):
        root = Path(os.environ['P1_ROOT'])
        font = m.glyphs((root/'p1-s35-kernel-elf-2645-01/vmlinux.original.elf').read_bytes(), True)
        data = (root/'p1-g01-prep-2645-01/capture-evidence-01/frame.ppm').read_bytes()
        self.assertEqual(m.sha(data), m.G01_SHA)
        w, h, rgb = m.ppm(data)
        self.assertEqual((w, h), (720, 1280))
        info = m.g01_check(rgb, font)[2]
        self.assertEqual(list(info['white_pixel_mismatches'].values()), [0, 6634, 6634, 6634])
        rogue = bytearray(rgb)
        rogue[0:3] = b'\xff'*3
        with self.assertRaises(ValueError):
            m.g01_check(rogue, font)


if __name__ == '__main__':
    unittest.main()
