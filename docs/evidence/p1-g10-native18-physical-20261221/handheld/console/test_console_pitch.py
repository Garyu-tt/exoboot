import unittest

import numpy as np

import console_pitch as c


def landmarks(lengths=c.COLUMNS, sx=8, sy=16, reflect=False):
    points=[]
    for i,letters in enumerate(lengths):
        for j in range(letters):
            for dy in (-3,-2,-1,0,1,2,3):
                x=(j+.5)*sx
                points.append((1280-x if reflect else x,7+i*sy+dy))
    return np.array(points).T


class Geometry(unittest.TestCase):
    def test_inverse(self):
        points=np.array([[278,1110],[1181,1080],[1214,1597],[216,1594]])
        result=np.stack(c.project(points,points),axis=1)
        np.testing.assert_allclose(result,[[0,0],[1280,0],[1280,720],[0,720]],atol=1e-8)

    def test_consistent(self):
        result=c.stats(*landmarks())
        self.assertAlmostEqual(result['column_pitch'],8.)
        self.assertAlmostEqual(result['row_pitch'],16.)
        self.assertAlmostEqual(result['relative_scale'],1.)

    def test_reversed_or_short(self):
        for lengths in (c.COLUMNS[::-1],c.COLUMNS[1:],c.COLUMNS[1:]+c.COLUMNS[:1]):
            with self.subTest(lengths=lengths), self.assertRaises(ValueError):
                c.stats(*landmarks(lengths))

    def test_anisotropy_and_reflection(self):
        for settings in (dict(sx=7),dict(sy=18),dict(sx=8.32,sy=15.36),dict(reflect=True)):
            with self.subTest(settings=settings), self.assertRaises(ValueError):
                c.stats(*landmarks(**settings))

    def test_wrong_session(self):
        with self.assertRaises(ValueError):
            c.check_serial(b'wrong session')


if __name__=='__main__':
    unittest.main()
