# SPDX-License-Identifier: MIT
import contextlib
import copy
import io
import json
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

import scanout as s

ROOT=Path(__file__).resolve().parent
BASE=(ROOT/'anisotropic.fixture.json').read_bytes()
PUBLIC=(ROOT/'g08-summary.json').read_bytes()


class Scanout(unittest.TestCase):
    def setUp(self):
        self.obj=json.loads(BASE)
        self.sample=self.obj['reads'][0]
        self.plane=self.sample['plane']

    def review(self):
        self.obj['reads'][1]=copy.deepcopy(self.sample)
        return s.decode(json.dumps(self.obj).encode())

    def test_public_measurements_leave_plane_unknown(self):
        actual=s.decode(PUBLIC)
        self.assertEqual(actual['native_at_open'], [720,1280])
        self.assertEqual(actual['presenter_rotation_cw'], 90)
        self.assertEqual(actual['fb0']['rotate'],0)
        self.assertEqual(actual['fbcon_rotate'],3)
        for key in ('active_path','layer_matches_plane','plane_transform','source_axis_scale',
                    'mode','src_xywh','dst_xywh','surface_query','framebuffer_size'):
            self.assertIsNone(actual[key],key)
        self.assertFalse(actual['two_matching_reads'] or actual['panel_transform_verified'])

    def test_axes_and_independent_pitch(self):
        report=s.decode(BASE)
        self.assertEqual(report['fb0']['stride'],2880)
        self.assertEqual(report['framebuffer_pitch0'],3072)
        self.assertEqual(report['mode'],[1280,720])
        self.assertEqual(report['src_xywh'],['0','0','720','1280'])
        self.assertEqual(report['dst_xywh'],[0,0,1280,720])
        self.assertEqual(report['source_axis_scale'],
                         dict(x_to='X',y_to='Y',x='16/9',y='9/16',anisotropic=True))
        self.assertTrue(report['layer_matches_plane'] and report['active_path'])
        self.assertFalse(report['dma_buffer_identity_verified'] or report['panel_transform_verified'])

    def test_rotation_and_reflection_bits(self):
        for i in range(4):
            for mask in (0,16,32,48):
                self.plane['rotation']=(1<<i)|mask
                r=self.review()
                self.assertEqual(r['plane_transform'],dict(rotate=i*90,reflect_x=bool(mask&16),
                                                            reflect_y=bool(mask&32)))
                scale=r['source_axis_scale']
                self.assertEqual(scale['anisotropic'], i%2==0)
                self.assertEqual((scale['x_to'],scale['y_to']),('Y','X') if i%2 else ('X','Y'))
                if i%2:
                    self.assertEqual((scale['x'],scale['y']),('1','1'))
        self.plane.update(rotation=128,rotation_bits={'rotate-270':7})
        self.assertEqual(self.review()['plane_transform']['rotate'],270)

    def test_quarter_turn_to_portrait_keeps_axes_separate(self):
        self.plane.update(rotation=2,CRTC_W=720,CRTC_H=1280)
        self.sample['crtc']['mode']=[720,1280]
        self.assertEqual(self.review()['source_axis_scale'],
                         dict(x_to='Y',y_to='X',x='16/9',y='9/16',anisotropic=True))

    def test_unknown_angle_is_not_zero(self):
        for key in ('rotation','rotation_bits'):
            val=self.plane.pop(key)
            r=self.review()
            self.assertIsNone(r['source_axis_scale'])
            self.assertIsNone(r['plane_transform'])
            self.assertTrue(r['active_path'])
            self.assertEqual(r['src_xywh'][-2:], ['720','1280'])
            self.plane[key]=val

    def test_surface_and_mode_are_not_inferred_from_fbdev(self):
        self.sample['surface']=[1280,720]
        self.sample['crtc'].pop('mode')
        r=self.review()
        self.assertEqual(r['native_at_open'],[720,1280])
        self.assertEqual(r['surface_query'],[1280,720])
        self.assertFalse(r['framebuffer_size_equals_surface'])
        self.assertIsNone(r['mode'])
        self.assertIsNone(r['destination_inside_mode'])
        self.sample.pop('surface')
        self.obj['fbcon_rotate']=0
        self.obj['fb0']['rotate']=3
        r=self.review()
        self.assertIsNone(r['surface_query'])
        self.assertEqual(r['plane_transform']['rotate'],0)
        self.assertTrue(r['source_axis_scale']['anisotropic'])

    def test_missing_properties_and_missing_binding(self):
        self.sample['layer'].pop('plane')
        self.sample['framebuffer']=None
        r=self.review()
        self.assertIsNone(r['layer_matches_plane'])
        self.assertIsNone(r['framebuffer_size_equals_surface'])
        self.assertIsNone(r['source_inside_framebuffer'])
        self.assertTrue(r['active_path'])
        self.plane['SRC_W']=None
        r=self.review()
        self.assertIsNone(r['src_xywh'])
        self.assertIsNone(r['source_axis_scale'])
        self.assertEqual(r['dst_xywh'],[0,0,1280,720])
        self.sample['connector']=None
        r=self.review()
        self.assertIsNone(r['active_path'])
        self.assertIsNone(r['dst_xywh'])
        self.assertEqual(r['surface_query'],[720,1280])

    def test_disabled_and_unknown_are_distinct(self):
        self.plane['FB_ID']=0
        self.sample.pop('framebuffer')
        self.assertIs(self.review()['active_path'],False)
        self.plane['FB_ID']=None
        self.assertIsNone(self.review()['active_path'])

    def test_subpixel_source_and_clipping(self):
        self.plane.update(SRC_X=32768,SRC_W=720*65536-32768,CRTC_X=-3)
        r=self.review()
        self.assertEqual(r['src_xywh'],['1/2','0','1439/2','1280'])
        self.assertEqual(r['source_axis_scale']['x'],'2560/1439')
        self.assertFalse(r['destination_inside_mode'])
        self.plane['SRC_X']+=1
        with self.assertRaises(ValueError):
            self.review()

    def test_single_or_changed_observation(self):
        self.plane['CRTC_W']=720
        with self.assertRaises(ValueError):
            s.evaluate(self.obj)
        self.obj['reads'].pop()
        with self.assertRaises(ValueError):
            s.evaluate(self.obj)

    def test_conflicting_object_identity(self):
        for item,field,val in [('layer','device',[226,1]),('layer','plane',22),('layer','crtc',22),
                               ('connector','CRTC_ID',22),('framebuffer','id',25),('plane','CRTC_ID',22)]:
            obj=self.sample[item]
            prior=obj[field]
            obj[field]=val
            with self.subTest(field=field),self.assertRaises(ValueError):
                self.review()
            obj[field]=prior

    def test_malformed_rotation_and_integer_fields(self):
        for key,val in [('rotation',0),('rotation',3),('rotation',64),('rotation',16),
                        ('rotation_bits',{'rotate-0':0,'reflect-x':0}),('rotation',True),
                        ('SRC_W',1.0),('SRC_H',0),('SRC_X',-1),('CRTC_X',1<<31),('FB_ID',False)]:
            old=self.plane[key]
            self.plane[key]=val
            with self.subTest(field=key),self.assertRaises(ValueError):
                self.review()
            self.plane[key]=old

    def test_strict_input_and_cli_pin(self):
        for bad in (b'',b' '*16385,b'{"schema":"bad",'+BASE[1:],b'{"extra":"x",'+BASE[1:]):
            with self.assertRaises(ValueError):
                s.decode(bad)
        for seal,status in ((s.hashlib.sha256(BASE).hexdigest(),0),('0'*64,2)):
            args=['scanout',str(ROOT/'anisotropic.fixture.json'),'--sha256',seal]
            with patch.object(sys,'argv',args),contextlib.redirect_stdout(io.StringIO()) as output:
                self.assertEqual(s.cli(),status)
            report=json.loads(output.getvalue())
            self.assertEqual(report['valid'],status==0)
            if status:
                self.assertEqual(report,dict(valid=False))


if __name__ == '__main__':
    unittest.main()
