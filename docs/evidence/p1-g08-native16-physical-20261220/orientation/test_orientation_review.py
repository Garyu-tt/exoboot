"""Numerical metadata only. Corner permutations form an independent oracle."""
from contextlib import redirect_stdout
from io import StringIO
import json
import os
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch
import orientation_review as r

# Destination corner indices for TL, TR, BR and BL. No dependency on bit order.
CORNERS = {'upright':'0123', 'mirror_left_right':'1032', 'mirror_top_bottom':'3210',
           'rotate180':'2301', 'transpose':'0321', 'cw90':'1230', 'ccw90':'3012',
           'anti_transpose':'2103'}
BACK = {'cw90':'ccw90','anti_transpose':'anti_transpose','transpose':'transpose','ccw90':'cw90'}


def then(a,b):
    order=''.join(CORNERS[b][int(i)] for i in CORNERS[a])
    return next(k for k,v in CORNERS.items() if order==v)


def fixture(n,h):
    pins={k+'_sha256':r.sha(('synthetic '+k).encode()) for k in ('binding','receipt','interval','frame')}
    common=dict(physical_panel_confirmed=False,guest_3d_confirmed=False,native_to_guest=BACK[n])
    anchors=[[57,52],[482,52],[57,64]]
    mapped=[[719-y if n in ('cw90','anti_transpose') else y,
             x if n in ('cw90','transpose') else 1279-x] for x,y in anchors]
    marker=dict(**pins,**common,coordinate_check=True,capture_producer=9,anchor_order='glyph box TL TR BL',
                source=dict(texture_size=[1280,720],crop=[0,0,1280,720],format=2,
                            y_0_top=False,full_texture=True),
                expected_storage_indices=[p[:] for p in anchors],
                guest_indices=anchors,expected_native_indices=[[667,57],[667,482],[655,57]],
                measured_native_indices=mapped,guest_to_native=n,matches_requested_orientation=n=='cw90',
                guest_to_handheld_if_unmodified=then(n,'ccw90'),
                marker_cells=71,ink_positions=980,nonce_ink_positions=539)
    downstream=then(BACK[n],h)
    photo=dict(sha256=r.sha(b'synthetic photo ID'),result='candidate',panel_basis='normalized_handheld_landscape',
               guest_to_panel=h,native_to_panel=downstream,best_offset=[0,0],
               guest_to_portrait_dpad_at_top=then(h,'cw90'),
               native_to_portrait_dpad_at_top=then(downstream,'cw90'),
               guest_axis_scales=[0.5625,1280/720] if h in BACK else [1,1],
               corners=[0,0,1280,0,1280,720,0,720],best_text=.94,best_nonce=.92,score_gap=.72,
               scores={k:(.92 if k==h else .2) for k in CORNERS})
    panel=dict(**common,mode='xmessage',frame_sha256=pins['frame_sha256'],
               source_sha256='34df45302c6f25030ef0f0b523e3a76e60a14d75fab78c09b535d46212c24ef7',
               glyphs=dict(cells=71,ink_pixels=980,text_origin=[57,52]),photo=photo)
    return marker,panel


class Review(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.m=r.analyzer(r.EXO)

    def test_all_32_pairs(self):
        for native in BACK:
            observed=set()
            for handheld in CORNERS:
                result=r.inspect_pair(self.m,*fixture(native,handheld))
                downstream=result['native_to_handheld']
                observed.add(downstream)
                self.assertEqual(then(native,downstream),handheld)
                target=result['normalized_guest_to_native_if_output_stable']
                self.assertEqual(then(target,downstream),'upright')
                self.assertEqual(result['requires_reflection'],target in
                                 ('mirror_left_right','mirror_top_bottom','transpose','anti_transpose'))
                self.assertEqual(result['requires_different_axis_order'],target not in BACK)
                angle=270 if native=='cw90' and handheld=='rotate180' else None
                self.assertEqual(result['trial_degrees'],angle)
                self.assertEqual(result['decision']=='inspect_composed_buffer_first',native!='cw90')
                self.assertFalse(any(result[k] for k in ('scene_pairing_verified_here','applied',
                                                       'physical_panel_confirmed','guest_3d_confirmed')))
            self.assertEqual(observed,set(CORNERS))

    def test_unpaired_public_history(self):
        folder=r.EXO/r.G03
        a=r.parse(r.sealed(folder/'g01-glyphs.json',
                'c99df0bf41fdd86c48868aea8b90f5a2878673ee2abfe68268cf8ca145ce9c32'))
        b=r.parse(r.sealed(folder/'G03-PANEL-2238.json',
                '7ba61da41142ce709c52d31929b56014392d3562712078d78ddff353dafe9eef'))
        self.assertEqual(a['native_to_guest'],'ccw90')
        self.assertIsNone(a['photo'])
        self.assertEqual((a['glyphs']['ink_pixels'],b['g03_higher_rows']),(3317,26))
        self.assertFalse(b['same_frame_capture_verified'])
        for wrong in [a,b]:
            with self.assertRaises((ValueError,KeyError)):
                r.inspect_pair(self.m,fixture('cw90','upright')[0],wrong)

    def test_exact_input_seals(self):
        root=Path(__file__).resolve().parent
        with tempfile.TemporaryDirectory(dir=root) as tmp:
            argv=['orientation_review.py']
            for name,data in zip(('marker','panel'),fixture('cw90','rotate180')):
                path=Path(tmp)/name
                raw=json.dumps(data).encode()
                path.write_bytes(raw)
                argv.extend([str(path),'--'+name+'-sha256',r.sha(raw)])
            for altered in ('','marker','panel'):
                args=argv[:]
                if altered:
                    args[args.index('--'+altered+'-sha256')+1]=r.sha(b'other')
                out=StringIO()
                with patch.object(sys,'argv',args),redirect_stdout(out):
                    self.assertEqual(r.main(),2 if altered else 0)
                result=json.loads(out.getvalue())
                self.assertEqual(result['trial_degrees'],None if altered else 270)
                self.assertFalse(result['applied'])

    def test_g03_like_only_if_same_pair(self):
        marker,panel=fixture('cw90','anti_transpose')
        self.assertEqual(panel['photo']['guest_to_portrait_dpad_at_top'],'mirror_top_bottom')
        self.assertEqual(panel['photo']['native_to_portrait_dpad_at_top'],'transpose')
        result=r.inspect_pair(self.m,marker,panel)
        self.assertEqual(result['native_to_handheld'],'mirror_top_bottom')
        self.assertIsNone(result['trial_degrees'])
        self.assertTrue(result['requires_reflection'] and result['requires_different_axis_order'])

    def test_offset_crop_and_score_thresholds(self):
        for flag in (False,True):
            marker,panel=fixture('cw90','upright')
            marker['source'].update(texture_size=[1399,811],crop=[57,38,1280,720],
                                    full_texture=False,y_0_top=flag)
            marker['expected_storage_indices']=([[114,720],[539,720],[114,708]] if flag else
                                                [[114,90],[539,90],[114,102]])
            panel['photo'].update(best_nonce=.55,score_gap=.18)
            panel['photo']['scores'].update(upright=.55,cw90=.37)
            self.assertEqual(r.inspect_pair(self.m,marker,panel)['decision'],'already_upright')
            marker['source']['y_0_top']=not flag
            with self.assertRaises(ValueError):
                r.inspect_pair(self.m,marker,panel)

    def test_conflicting_reports(self):
        for scope,key,value in [('panel','frame_sha256',r.sha(b'other frame')),('panel','mode','g01'),
                                ('panel','native_to_guest','cw90'),('marker','guest_indices',[]),
                                ('marker','measured_native_indices',[]),('marker','nonce_ink_positions',538),
                                ('marker','physical_panel_confirmed',True),('marker','capture_producer',True),
                                ('photo','native_to_panel','upright'),('photo','result','inconclusive'),
                                ('photo','best_nonce',.3),('photo','score_gap',.17999),
                                ('photo','corners',[1]*8),('photo','best_offset',[2,0]),
                                ('photo','native_to_portrait_dpad_at_top','upright')]:
            marker,panel=fixture('cw90','rotate180')
            {'panel':panel,'marker':marker,'photo':panel['photo']}[scope][key]=value
            with self.subTest(key=key),self.assertRaises(ValueError):
                r.inspect_pair(self.m,marker,panel)
        marker,panel=fixture('cw90','rotate180')
        panel['photo']['scores']['upright']=.92
        with self.assertRaises(ValueError):
            r.inspect_pair(self.m,marker,panel)
        for raw in (b'{"photo":{},"photo":{}}',b'{"score":NaN}'):
            with self.assertRaises(ValueError):
                r.parse(raw)


def load_tests(loader, tests, pattern):
    # Import the published tests with both optional private input hooks disabled.
    with patch.dict(os.environ,{},clear=True),patch.dict(sys.modules,{'panel_geometry':r.analyzer(r.EXO)}):
        existing=r.prepared(r.EXO,1)
    tests.addTests(loader.loadTestsFromModule(existing))
    return tests


if __name__=='__main__':
    unittest.main()
