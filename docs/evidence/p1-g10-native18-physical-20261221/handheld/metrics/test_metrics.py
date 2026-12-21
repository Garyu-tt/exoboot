"""Numerical controls only. All points and report fields here are synthetic."""
from copy import deepcopy
from fractions import Fraction as F
import json
import random
import unittest

import metrics as m

MAPS=(lambda u,v:(u,v),lambda u,v:(1-u,v),lambda u,v:(u,1-v),lambda u,v:(1-u,1-v),
      lambda u,v:(v,u),lambda u,v:(1-v,u),lambda u,v:(v,1-u),lambda u,v:(1-v,1-u))
CORNERS=((0,0),(1,0),(1,1),(0,1))


def camera(u,v):
    # A perspective camera with skew and nonzero translations.
    return [(132+2320*u+74*v)/(1+.07*u-.045*v),(170+91*u+1190*v)/(1+.07*u-.045*v)]


def layout(k=0,sx=1,sy=1,shift=0):
    def normalized(x,y):
        return MAPS[k]((x*sx+shift)/1280,(y*sy)/720)
    def photo(x,y):
        return camera(*normalized(x,y))
    l,t,r,b=52,64,588,270
    win=[normalized(x,y) for x,y in [(l,t),(r,t),(r,b),(l,b)]]
    x,y=zip(*win)
    return dict(photo_size=[2650,1600],panel=[camera(*p) for p in CORNERS],
                panel_error=.3,feature_error=1,layout_error=.5,text_origin=[80,106],
                window=[camera(u,v) for u,v in [(min(x),min(y)),(max(x),min(y)),
                    (max(x),max(y)),(min(x),max(y))]],guest_window=[l,t,r,b],
                line=[photo(80.5,106.5),photo(505.5,106.5)],
                feature=photo(64,78),guest_feature=[64,78])


def report():
    pts=[[80,106],[505,106],[80,118]]
    frame=m.sealed.digest(b'synthetic numbers only')
    g=dict(schema='virtual-marker-geometry-v1',result='matched',frame_sha256=frame,
           font_sha256=m.marker.FONT,expected='wide-y',marker_verified=True,
           matches_requested_orientation=True,guest_to_native='mirror_top_bottom',
           parity=-1,cells=71,unique_nonce_digits=32,text_origin=[80,106],
           anchor_order='glyph box TL TR BL',guest_indices=pts,
           projected_centers_xy=[[(i+.5)*9/16,1280-(j+.5)*16/9] for i,j in pts])
    return dict(schema='g10-bound-geometry-v1',verified=True,sealed_collection_linked=True,
                physical_panel_confirmed=False,guest_3d_confirmed=False,frame_sha256=frame,geometry=g)


class Numeric(unittest.TestCase):
    def test_eight_net_and_downstream(self):
        for k,name in enumerate(m.panel.PANEL):
            with self.subTest(code=k):
                out=m.analyse(dict(layout(k),frame_sha256=report()['frame_sha256']),report())
                self.assertEqual(out['result'],'geometry_candidate')
                self.assertEqual(out['upright_candidate'],k==0)
                self.assertEqual(out['guest_to_handheld'],name)
                self.assertEqual(out['directions'],[name])
                self.assertEqual(out['mirrored'],k in (1,2,4,7))
                self.assertFalse(out['physical_panel_confirmed'] or out['camera_pairing_verified'])
                i=m.panel.PANEL.index(out['producer_to_handheld_if_wide_y'])
                for u,v in CORNERS:
                    self.assertEqual(MAPS[i](u,1-v),MAPS[k](u,v))
                lo,hi=out['handheld_pixel_aspect_xy']
                self.assertLess(lo,81/256 if k>=4 else 1)
                self.assertGreater(hi,81/256 if k>=4 else 1)

    def test_aspect_and_shift(self):
        for k in range(8):
            for sx,sy in ((1,.57),(.55,1),(1,1.3)):
                r=m.analyse(layout(k,sx,sy))
                self.assertEqual(r['result'],'aspect_mismatch')
                self.assertFalse(r['review_digest_supplied'])
                lo,hi=r['relative_aspect_bounds']
                self.assertLessEqual(lo,sx/sy)
                self.assertGreaterEqual(hi,sx/sy)
            r=m.analyse(layout(k,shift=30))
            self.assertEqual(r['result'],'layout_mismatch')

    def test_intervals_contain_perturbed_camera(self):
        rng=random.Random(243)
        a=layout()
        pts=[tuple(map(m.scalar,q)) for q in a['panel']]
        base=m.panel.projector(*a['photo_size'],[v for p in pts for v in p])
        bounded=m.rectify(pts,F(1),F(2),base)
        exact=m.rectify(pts,F(0),F(0),base)
        for _ in range(80):
            u,v=rng.uniform(.02,.98),rng.uniform(.02,.98)
            x,y=camera(u,v)
            ab=exact((m.scalar(x),m.scalar(y)))
            self.assertAlmostEqual(float(ab[0][0]),u,places=10)
            self.assertAlmostEqual(float(ab[1][0]),v,places=10)
            shifted=[[v+rng.choice((-1,1)) for v in p] for p in pts]
            proj=m.panel.projector(*a['photo_size'],[v for p in shifted for v in p])
            x,y=proj(u,v)
            qx,qy=bounded((m.scalar(x+rng.choice((-2,2))),m.scalar(y+rng.choice((-2,2)))))
            self.assertTrue(qx[0]<=u<=qx[1] and qy[0]<=v<=qy[1])

    def test_indeterminate_or_inconsistent(self):
        q=layout()
        self.assertEqual(m.analyse(dict(q,feature_error=8))['result'],'inconclusive')
        self.assertEqual(m.analyse(dict(q,feature=q['line'][0]))['result'],'inconclusive')
        self.assertEqual(m.analyse(dict(q,line=q['line'][::-1]))['result'],'layout_mismatch')
        self.assertEqual(m.analyse(dict(q,feature=camera(.09,.098)))['result'],'layout_mismatch')
        v=deepcopy(q)
        v['window'][0][0]+=15
        self.assertEqual(m.analyse(v)['result'],'inconclusive')

    def test_bad_coordinates(self):
        q=layout()
        for bad in (dict(guest_window=[80,104,300,140]),dict(guest_feature=[110,106.5]),
                    dict(guest_feature=[555,84]),dict(panel=q['panel'][::-1]),
                    dict(panel=[q['panel'][0]]*4),dict(feature=[float('nan'),23]),
                    dict(feature=[0,0]),dict(panel_error=-1),dict(feature_error=False),
                    dict(text_origin=[70,200]),dict(line=[]),dict(unknown=True)):
            with self.subTest(change=bad), self.assertRaises((ValueError,TypeError)):
                m.analyse(dict(q,**bad))

    def test_review_and_framing(self):
        q=dict(layout(),frame_sha256=report()['frame_sha256'])
        raw=json.dumps(report()).encode()
        for stale in (layout(),dict(q,frame_sha256=m.sealed.digest(b'stale'))):
            with self.assertRaises((KeyError,ValueError)):
                m.analyse(stale,report())
        with self.assertRaises(ValueError):
            m.sealed.parse(raw+b' ',m.sealed.digest(raw))
        with self.assertRaises(ValueError):
            m.sealed.parse(b'{"x":1,"x":1}')
        for field,value in [('verified',1),('sealed_collection_linked',False),
                            ('frame_sha256',m.sealed.digest(b'other'))]:
            with self.assertRaises(ValueError):
                m.analyse(q,dict(report(),**{field:value}))
        for field,value in [('result','different_orientation'),('marker_verified',False),
                            ('unique_nonce_digits',31),('guest_to_native','upright'),
                            ('guest_indices',[]),('projected_centers_xy',[]),('text_origin',[80,105])]:
            r=report()
            r['geometry'][field]=value
            with self.assertRaises(ValueError):
                m.analyse(q,r)

    def test_closed_threshold_and_axis_confusion(self):
        # A purely geometric identity projection with exact known integer corners.
        q=dict(layout(),panel=[[0,0],[1280,0],[1280,720],[0,720]],photo_size=[1280,720],
               panel_error=0,layout_error=0,feature_error=0,
               window=[[52,64],[588,64],[588,270],[52,270]],
               line=[[80.5,106.5],[505.5,106.5]],feature=[64,78])
        self.assertTrue(m.analyse(q)['upright_candidate'])
        self.assertEqual(m.analyse(dict(q,feature_error=15))['result'],'inconclusive')
        # Mismatched source corner order on the window alone cannot silently pass.
        swapped=q['window'][1:]+q['window'][:1]
        self.assertFalse(m.analyse(dict(q,window=swapped))['upright_candidate'])
        for width,expected in [(509.2,'layout_mismatch'),(509.19,'aspect_mismatch'),
                               (562.8,'layout_mismatch'),(562.81,'aspect_mismatch')]:
            r=round(52+width,2)
            win=[[52,64],[r,64],[r,270],[52,270]]
            self.assertEqual(m.analyse(dict(q,window=win))['result'],expected)


if __name__=='__main__':
    unittest.main()
