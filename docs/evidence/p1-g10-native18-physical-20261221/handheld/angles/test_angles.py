import unittest
import angles as a


class Angles(unittest.TestCase):
    def test_one_side_and_one_obstructed_corner(self):
        for width in (900,1200):
            for skew in (0,1):
                for k,name in enumerate(a.m.panel.PANEL):
                    for field in ("panel","window"):
                        for i in range(4):
                            d = a.synthetic(width,skew,k,12)
                            self.assertEqual(a.from_edge(d,field,i),name)
                            d[field][i] = None
                            self.assertEqual(a.three_corners(d,field),name)
                            with self.assertRaises((ValueError,TypeError)):
                                a.m.analyse(d)

    def test_parity_and_angles(self):
        for width in (900,1200):
            for skew in (0,1):
                for k,name in enumerate(a.m.panel.PANEL):
                    d = a.synthetic(width,skew,k,12)
                    choices,certain = a.diagnostic(d)
                    self.assertEqual(len(choices),2)
                    self.assertEqual([x[0] for x in certain],[name])
                    self.assertLess(certain[0][1],11)
                    self.assertGreater(certain[0][2],970)

    def test_upper_mark(self):
        for k,name in enumerate(a.m.panel.PANEL):
            d = a.synthetic(1200,1,k,-12)
            self.assertEqual(a.from_edge(d,"panel",0),name)

    def test_failures(self):
        for gap in (0,1):
            d = a.synthetic(900,1,0,gap)
            self.assertIsNone(a.from_edge(d,"panel",0))
            self.assertFalse(a.diagnostic(d)[1])
        d = a.synthetic(900,1,0,12)
        d["panel"][0] = d["panel"][2] = None
        with self.assertRaises(ValueError):
            a.three_corners(d,"panel")
        d = a.synthetic(900,1,0,12)
        d["line"][1] = d["line"][0]
        self.assertIsNone(a.from_edge(d,"panel",0))
        d = a.synthetic(900,1,0,12)
        d["panel"][0],d["panel"][1] = d["panel"][1],d["panel"][0]
        self.assertIsNone(a.from_edge(d,"panel",0))

    def test_layout_and_direction_are_separate(self):
        for width in (900,1200):
            for skew in (0,1):
                wide = a.one(width,skew,32)
                self.assertEqual(wide["published_direction_count"],8)
                self.assertEqual(wide["full_geometry"],0)
                self.assertEqual(a.one(width,skew,32,.3,.3)["full_geometry"],8)

    def test_wrong_semantics_can_flip_direction(self):
        d = a.synthetic(900,0,0,12)
        d["line"].reverse()
        self.assertEqual(a.from_edge(d,"panel",1),"mirror_left_right")
        self.assertFalse(a.m.analyse(d)["upright_candidate"])
