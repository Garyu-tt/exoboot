"""Coordinates only, independent direct map from guest edges to a handheld rectangle."""
import math
import unittest
from pathlib import Path
import compare as c

MAPS = (lambda x,y:(x,y), lambda x,y:(1-x,y),
        lambda x,y:(x,1-y), lambda x,y:(1-x,1-y),
        lambda x,y:(y,x), lambda x,y:(1-y,x),
        lambda x,y:(y,1-x), lambda x,y:(1-y,1-x))


def direct(down, corner, old=False):
    def project(x,y):
        u,v = (640+x)/1280,(360+y)/720
        a,b = down(1-v,u) if old else down(u,1-v)
        return a*1280-640,b*720-360
    def box(x,y,r):
        p,q=project(x-r,y-r),project(x+r,y+r)
        return [abs(i-j) for i,j in zip(p,q)]
    x = -24 if corner[0]=='L' else 24
    y = -24 if corner[1]=='T' else 24
    return box(0,0,32)+box(x,y,8)+list(project(x,y))


def intervals(v, err=0.01):
    return [(x-err,x+err) for x in v]


class Test(unittest.TestCase):
    def test_all_routes_and_corners(self):
        for d,down in enumerate(MAPS):
            for source in ('LT','RT','LB','RB'):
                obs=direct(down, source)
                cases=c.compare(intervals(obs))['cases']
                self.assertEqual(len(cases), 4)  # source notch unspecified
                match=[k for k in cases if source in k['possible_guest_notches']]
                self.assertEqual(len(match), 1)
                self.assertEqual(match[0]['downstream'], c.NAMES[d])
                eff = MAPS[c.NAMES.index(match[0]['guest_to_panel'])]
                for u,v in [(0,0),(1,0),(0,1)]:
                    self.assertEqual(eff(u,v), down(u,1-v))
                old=direct(down,source,True)
                stable=(old[0]>100 and old[4]>0 and old[5]>0)
                self.assertEqual(match[0]['if_unchanged_from_g09'],source if stable else None)
                sign=1 if d in (0,3,4,7) else -1
                for a,b in zip(obs,[old[1]*16/9,old[0]*9/16,old[3]*16/9,
                                    old[2]*9/16,sign*old[5]*16/9,sign*old[4]*9/16]):
                    self.assertAlmostEqual(a,b,places=9)

    def test_g09_projection(self):
        path=Path(__file__).resolve().parents[2]
        p=c.projection(path)
        self.assertEqual(p['threshold_trials'],25)
        self.assertIsNone(p['confidence_level'])
        self.assertAlmostEqual(p['g09_ratio_projected'][0],0.99160706,7)
        self.assertAlmostEqual(p['g09_ratio_projected'][1],1.00469162,7)

    def test_neither_correction_nor_parity_from_center(self):
        s=c.compare([(61,66),(61,66)])
        self.assertEqual(len(s['cases']),4)
        self.assertFalse(s['notch_observed'])
        self.assertEqual(s['outer_models'],['square'])
        self.assertFalse(s['physical_orientation_verified'])
        self.assertEqual(c.compare([(55,56)]*2)['outer_models'],[])
        self.assertEqual(c.compare([(55,56)]*2)['ratio_only'],['square'])
        self.assertEqual(c.compare([(35,37),(110,116)])['cases'],[])

    def test_wide_uncertainty(self):
        r=c.compare([(60,116),(32,66),(8,29),(8,20),(-45,45),(-25,25)])
        self.assertEqual(r['outer_models'],['square','crossed'])
        self.assertEqual(len(r['cases']),8)
        self.assertTrue(all(len(item['possible_guest_notches'])==4 for item in r['cases']))

    def test_still_two_possibilities(self):
        for sign,names in [(-1,{'upright','rotate180'}),(1,{'mirror_left_right','mirror_top_bottom'})]:
            r=c.compare(intervals([64,64,16,16,sign*24,sign*24],2))
            stable=[k for k in r['cases'] if k['if_unchanged_from_g09']]
            self.assertEqual({k['guest_to_panel'] for k in stable},names)
        for corner in [(-24,24),(24,-24)]:
            r=c.compare(intervals([64,64,16,16,*corner],2))
            self.assertFalse(any(k['if_unchanged_from_g09'] for k in r['cases']))

    def test_closed_bounds_and_refusal(self):
        bounds=[(64,65),(63,64),(15,16),(16,17),(-25,-24),(-24,-23)]
        self.assertEqual(len(c.compare(bounds)['cases']),4)
        bounds[4]=(-25,math.nextafter(-24,-25))
        self.assertEqual(c.compare(bounds)['cases'],[])
        for bad in [[],[(60,61)],[(1,2)]*5,[(1,2),(4,)],[(64,63),(63,64)],
                    [(0,64),(61,67)],[(1,2),(1,721)],[(True,2)]*2,
                    [(10,20),(1,math.inf)],[(math.nan,60)]*2]:
            with self.assertRaises(ValueError):
                c.compare(bad)


if __name__=='__main__':
    unittest.main()
