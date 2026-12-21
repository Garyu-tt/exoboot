"""Synthetic numeric tests only. No capture is required or modified."""
from pathlib import Path
import runpy
import unittest

v = runpy.run_path(str(Path(__file__).with_name('verify.py')))
W,H,BLUE = 720,1280,(16,32,64)


class Verify(unittest.TestCase):
    def test_interior_controls(self):
        for inner,above,bright in [((255,255,255),1,1), ((128,128,128),1,1),
                                   ((17,32,64),1,0), ((0,0,0),0,0), (BLUE,0,0)]:
            data = b''.join(bytes(inner if (x,y)==(3,2) else BLUE if 1<=x<6 and 1<=y<4
                                  else (255,255,255)) for y in range(5) for x in range(7))
            r = v['measure'](data,7,5)
            self.assertEqual(r['native_xyxy'],[1,1,6,4])
            self.assertEqual(r['pixels'],15)
            self.assertEqual(r['above_background'],above)
            self.assertEqual(r['all_channels_ge128'],bright)
            self.assertEqual(r['whole_all_channels_ge128'],20+bright)
            self.assertEqual(r['exact_102040'],14+(inner==BLUE))

    def test_invalid_support(self):
        self.assertRaises(ValueError,v['measure'],b'\x01\x01\x01',1,1)
        self.assertRaises(ValueError,v['measure'],b'\x01\x02\x03',1,2)

    def test_all_tiny_grids(self):
        for mask in range(512):
            rows = [[BLUE if mask & (1<<(y*3+x)) else (0,0,0) for x in range(3)] for y in range(3)]
            areas = [(b-t)*(r-l) for t in range(3) for b in range(t+1,4)
                     for l in range(3) for r in range(l+1,4)
                     if all(rows[y][x]==BLUE for x in range(l,r) for y in range(t,b))]
            self.assertEqual(v['largest_fill'](rows,0,0)[0],max(areas,default=0))

    def test_projection(self):
        self.assertEqual(v['guest_edges']([0,0,720,1280]),[0,0,1280,720])
        self.assertEqual(v['guest_edges']([9,16,18,32]),[16,702,32,711])

    def test_linear_fixture(self):
        # Independent center interpolation in real arithmetic at different bounds.
        raster = bytearray(3*W*H)
        edges = [57,50,145,86]
        coords = []
        def alpha(x,begin,end):
            return max(0.0,min(1.0,x-begin+0.5,end-x+0.5))
        for y in range(1110,1210):
            for x in range(24,90):
                f = alpha((x+.5)*16/9,57,145)*alpha((H-y-.5)*9/16,50,86)
                rgb = bytes(round(c*f) for c in BLUE)
                if rgb[0]<rgb[1]<rgb[2]:
                    coords.append((x,y))
                k = 3*(W*y+x)
                raster[k:k+3] = rgb
        xx,yy = zip(*coords)
        box=[min(xx),min(yy),max(xx)+1,max(yy)+1]
        fit = v['linear_fit'](raster,box)
        near = [a['guest_xyxy'] for a in fit['integer_edge_candidates'] if a['max_rgb_error']<=1]
        self.assertEqual(near,[edges])

    def test_departures(self):
        raw=bytearray(3*5*8)
        raw[1] = 1
        raw[3*(6*5+4)] = 2
        raw[3*(7*5+2)+2] = 3
        self.assertEqual(v['repeat_departures'](raw,5,8,2),[dict(xyxy=[2,6,5,8],pixels=2)])

    def test_format_and_metadata(self):
        data=v['HEADER']+bytes(3*W*H)
        d=dict(schema="p1-hoag-virtual-capture-v1", native_width=W, native_height=H,
               crop=[0,0,H,W], view=[H,W], flip_y=1, rotation=0, format="P6 RGB8 top-left",
               kind="resource", cause="flush", pixel_bytes=3*W*H, capture_uploaded_pixels=False,
               physical_panel_observed=False, performance_measurement=False,
               capture_source="composed-back-buffer", presentation_confirmed=True,
               producer=2, consumer=2, frame=2, requested_after_frame=1)
        self.assertEqual(len(v['decode'](data,d)),3*W*H)
        for key,bad in [('producer',1),('kind','clear'),('rotation',90),('crop',[0,0,1,2]),
                        ('flip_y',True),('physical_panel_observed',True)]:
            self.assertRaises(ValueError,v['decode'],data,dict(d,**{key:bad}))
        for invalid in [data[1:],data+b'\n',b'P3'+data[2:]]:
            self.assertRaises(ValueError,v['decode'],invalid,d)


if __name__=="__main__":
    unittest.main()
