"""Offline regression for the selected Switch Lite profile."""
from pathlib import Path
import sys
import unittest

import hoag_output

EV = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(EV / 'p1-stock-installed1280-candidate-20261220'))
import candidate


class PanelTests(unittest.TestCase):
    def setUp(self):
        self.base = candidate.profile()

    def test_only_one_changed_argument(self):
        new = hoag_output.select(self.base)
        self.assertEqual(self.base, candidate.profile())
        self.assertEqual(len(new), len(self.base))
        self.assertEqual([(a, b) for a, b in zip(self.base, new) if a != b],
                         [('--gpu-output=720x1280:90', '--gpu-output=1280x720:0')])
        self.assertEqual(len(hoag_output.wire(new)), 1039)

    def test_top_and_right(self):
        p = hoag_output.config()
        # Coordinates have their origin at top left. Rotate clockwise.
        x, y = 1, 0  # Old top points to the right.
        for _ in range(p['relative_clockwise'] // 90):
            x, y = -y, x
        self.assertEqual((x, y), (0, -1))
        self.assertEqual((p['guest_width'], p['guest_height']), (1280, 720))

    def test_reject_already_selected_or_mixed(self):
        for changed in [hoag_output.select(self.base), self.base + [hoag_output.config()['option']],
                        [v.replace('720x1280:90', '720x1280:270') for v in self.base],
                        [v.replace('720x1280:90', '720x1280:0') for v in self.base],
                        self.base[:-1]]:
            with self.subTest(count=len(changed)), self.assertRaises(ValueError):
                hoag_output.select(changed)


if __name__ == '__main__':
    unittest.main()
