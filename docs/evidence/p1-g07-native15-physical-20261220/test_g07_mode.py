"""Synthetic mode records. No devices, guest processes or private inputs."""
import json
import unittest
import verify_g07_mode as v

MODE = (b'(II) modeset(0): Modeline "640x480"x59.9   25.18  640 656 752 800  '
        b'480 490 492 525 -hsync -vsync (31.5 kHz e)')


def sample():
    rows = [b'[   600.%03d] ' % i + row for i, row in enumerate([MODE]*22+list(v.EXPECTED))]
    body = b'\r\n'.join([v.LOG] + rows + [b'', v.ERR, b'synthetic-private-line', v.DISK])
    return v.BEGIN + b'earlier poll' + v.END + v.BEGIN + body + v.END


class Mode(unittest.TestCase):
    def test_selection(self):
        report = v.classify(sample())
        self.assertEqual((report['modelines'], report['selected_log_ms']), (22, 600024))
        self.assertEqual(report['initial_width'], 1280)
        self.assertNotIn('private', json.dumps(report))

    def test_bad_rows(self):
        data = sample()
        for old, new in [(v.LOG, v.ERR), (v.ERR, v.LOG), (v.DISK, b'missing'),
                         (b'Virtual-1 connected', b'Virtual-1 disconnected'),
                         (b'1280x720', b'720x1280'), (b'+0+0', b'-1+0'),
                         (b'96, 96', b'72, 72'), (b'fb" already', b'fb" possibly'),
                         (b'600.010', b'600.001'), (b'600.022', b'no time'),
                         (b'25.18 ', b'nan '), (b'hsync', b'vsync'),
                         (b'600.019] ', b'600.019] \r\n'), (v.BEGIN, b''),
                         (v.END, b''), (v.LOG, b'0\r\n'+v.LOG),
                         (v.DISK, v.DISK+b'\r\nG02_STATUS_READY')]:
            with self.subTest(change=old):
                self.assertIn(old, data)
                with self.assertRaises(ValueError):
                    v.classify(data.replace(old, new, 1))

    def test_misplaced_selection(self):
        data = sample()
        # The right row in stderr cannot rescue the wrong mode in Xorg.log.
        with self.assertRaises(ValueError):
            v.classify(data.replace(b'1280x720', b'800x600').replace(v.DISK, v.EXPECTED[2]+b'\r\n'+v.DISK))
        with self.assertRaises(ValueError):
            v.classify(data.replace(v.EXPECTED[1], v.EXPECTED[2]))


if __name__ == '__main__':
    unittest.main()
