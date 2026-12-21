#!/usr/bin/env python3
"""Numeric panel registration only. No image, capture, or device access."""
import argparse
from fractions import Fraction as F
import hashlib
import json
import math
from pathlib import Path
import types

HERE = Path(__file__).resolve().parent
EV = HERE.parents[2]


def load(relative, seal):
    path = EV/relative
    if path.is_symlink() or not path.is_file() or path.stat().st_size > 32768:
        raise ValueError('missing source')
    data = path.read_bytes()
    if hashlib.sha256(data).hexdigest()!=seal:
        raise ValueError('source changed')
    m = types.ModuleType(path.stem)
    m.__file__ = str(path)
    exec(compile(data,str(path),'exec'),m.__dict__)
    return m


panel = load('p1-g03-native11-physical-20261219/panel_geometry.py',
             '0d40ba16122b9b3497314c2e334223c6fda033710e4b903d388c1c5fc8cb6d50')
sealed = load('p1-g10-native18-physical-20261221/coordinates/readback_geometry.py',
              '21f34b4f17fd87987aba0825dad2b7b5a032ddcec819610db5eec19e4ed6f035')
marker = sealed.marker_module()
need = sealed.need
need(marker.NAMES == panel.PANEL and marker.EXPECTED['wide-y']==2)
W,H = 1280,720
BAND = (F(95,100),F(105,100))


def scalar(x):
    need(type(x) in (float,int) and math.isfinite(x) and abs(x)<=100000)
    return F(str(x))


def point(p,w,h,err=0):
    need(type(p) is list and len(p)==2)
    a,b=map(scalar,p)
    need(err<=a<=w-err and err<=b<=h-err)
    return a,b


def source(data, report):
    x,y=data['text_origin']
    need(type(x) is type(y) is int and 40<=x<=136 and 40<=y<=169)
    centers=[(F(2*i+1,2),F(2*j+1,2)) for i,j in ((x,y),(x+425,y),(x,y+12))]
    if report is not None:
        sealed.check_fields(report,schema='g10-bound-geometry-v1',verified=True,
                            sealed_collection_linked=True,physical_panel_confirmed=False,
                            guest_3d_confirmed=False)
        sealed.pin(report['frame_sha256'])
        g=report['geometry']
        sealed.check_fields(g,schema='virtual-marker-geometry-v1',result='matched',
                            frame_sha256=report['frame_sha256'],font_sha256=marker.FONT,
                            expected='wide-y',marker_verified=True,matches_requested_orientation=True,
                            guest_to_native=marker.NAMES[2],parity=-1,cells=71,unique_nonce_digits=32,
                            text_origin=[x,y],anchor_order='glyph box TL TR BL',
                            guest_indices=[[x,y],[x+425,y],[x,y+12]],
                            projected_centers_xy=[[float(i*9/16),1280-float(j*16/9)] for i,j in centers])
    return centers


def area(a,b,c,ea,eb,ec):
    # Signed twice-area. Exact bound from six linear derivatives plus
    # pairwise determinants of independent L-infinity coordinate errors.
    A=(b[0]-a[0])*(c[1]-a[1])-(c[0]-a[0])*(b[1]-a[1])
    dist=lambda p,q:abs(p[0]-q[0])+abs(p[1]-q[1])
    E=ea*dist(b,c)+eb*dist(c,a)+ec*dist(a,b)+2*(ea*eb+ea*ec+eb*ec)
    need(A>E)
    return A-E,A+E


def rectify(corners, ce, pe, projector):
    a,b,c,d=corners
    abc,bcd,cda,dab=(area(corners[i],corners[(i+1)%4],corners[(i+2)%4],ce,ce,ce)
                     for i in range(4))
    def ratio(a,b,c,d,e,f):
        low,high=a[0]*b[0]*c[0],a[1]*b[1]*c[1]
        return low/(low+d[1]*e[1]*f[1]),high/(high+d[0]*e[0]*f[0])
    def at(p):
        top,right,bottom,left=(area(corners[i],corners[(i+1)%4],p,ce,ce,pe) for i in range(4))
        u=ratio(left,bcd,abc,right,dab,cda)
        v=ratio(top,cda,bcd,bottom,abc,dab)
        # Exact agreement with the pinned forward projector at zero error
        # is checked independently in the tests.
        if not ce and not pe:
            need(math.dist(projector(u[0],v[0]),p)<1e-6)
        return u,v
    return at


def back(code,p):
    x,y=p
    if code&1: x=(1-x[1],1-x[0])
    if code&2: y=(1-y[1],1-y[0])
    if code&4: x,y=y,x
    return tuple(i*W for i in x),tuple(i*H for i in y)


def intersects(a,b):
    return max(a[0],b[0])<=min(a[1],b[1])


def hits(p,xy,err=0):
    return all(intersects(ab,(i-err,i+err)) for ab,i in zip(p,xy))


def dimensions(win):
    # Window measurements in physical TL,TR,BR,BL order, after inverse map.
    lengths=[]
    for axis,lower,upper in [(0,(0,3),(1,2)),(1,(0,1),(2,3))]:
        def edge(indices):
            a,b=(win[i][axis] for i in indices)
            return max(a[0],b[0]),min(a[1],b[1])
        a,b=edge(lower),edge(upper)
        if a[0]>a[1] or b[0]>b[1] or b[0]<=a[1]:
            return None
        lengths.append((b[0]-a[1],b[1]-a[0]))
    return lengths


def analyse(data,report=None):
    keys={'photo_size','panel','panel_error','feature_error','layout_error',
          'window','guest_window','text_origin','line','feature','guest_feature'}
    if report is not None:
        keys.add('frame_sha256')
        need(data['frame_sha256']==report['frame_sha256'])
    need(set(data)==keys)
    w,h=data['photo_size']
    need(type(w) is type(h) is int and 0<w<=100000 and 0<h<=100000)
    ce,pe,le=(scalar(data[k]) for k in ('panel_error','feature_error','layout_error'))
    need(min(ce,pe,le)>=0 and len(data['panel'])==len(data['window'])==4 and len(data['line'])==2)
    corners=[point(p,w,h,ce) for p in data['panel']]
    proj=panel.projector(w,h,[n for xy in corners for n in xy])
    at=rectify(corners,ce,pe,proj)
    # The caller labels both rectangles in handheld order, independently of text.
    wp=[point(p,w,h,pe) for p in data['window']]
    panel.projector(w,h,[n for xy in wp for n in xy])
    win=list(map(at,wp))
    marks=[at(point(p,w,h,pe)) for p in [*data['line'],data['feature']]]
    start,end,_=source(data,report)
    l,t,r,b=map(scalar,data['guest_window'])
    need(le<=l and le<=t and r<=W-le and b<=H-le and
         l+le<=start[0] and end[0]<=r-le and t+le<=start[1] and start[1]+12<=b-le)
    source_corners=[(l,t),(r,t),(r,b),(l,b)]
    fx,fy=point(data['guest_feature'],W,H)
    need(l<=fx<(l+r)/2-le and t<=fy<(t+b)/2-le and abs(fy-start[1])>le)
    out=dict(schema='g10-handheld-metrics-v1',review_digest_supplied=report is not None,
             physical_panel_confirmed=False,camera_pairing_verified=False,
             guest_3d_confirmed=False,result='inconclusive',upright_candidate=False,directions=[])
    if report is not None:
        out['frame_sha256']=report['frame_sha256']
    candidates=[]
    for k,name in enumerate(panel.PANEL):
        p,q,f=[back(k,z) for z in marks]
        # Determine handedness from the directed line and a transverse landmark.
        upper,lower=(f[1],p[1]) if fy<start[1] else (p[1],f[1])
        if q[0][1]<=p[0][0] or not intersects(p[1],q[1]) or upper[0]>=lower[1]:
            continue
        out['directions'].append(name)
        if q[0][0]<=p[0][1] or upper[1]>=lower[0]:
            continue
        # Reorder window vertices by the published symmetry, never by a best fit.
        indices=[(0,1,3,2)[int(u)+2*int(v)] for u,v in
                 (panel.unit_map(k,i,j) for i,j in ((0,0),(1,0),(1,1),(0,1)))]
        guest=[back(k,win[i]) for i in indices]
        ok=(all(hits(z,xy,le) for z,xy in zip(guest,source_corners))
            and hits(p,start) and hits(q,end) and hits(f,(fx,fy),le))
        candidates.append((k,ok,dimensions(guest)))
    if len(out['directions'])!=1 or len(candidates)!=1:
        return out
    k,ok,dims=candidates[0]
    out.update(guest_to_handheld=panel.PANEL[k],
               producer_to_handheld_if_wide_y=panel.PANEL[panel.compose(2,k)],
               axes_exchanged=bool(k&4),mirrored=bool(k.bit_count()%2),
               coordinates_compatible=ok)
    if dims is None:
        return out
    sx,sy=[(ab[0]/(length+2*le),ab[1]/(length-2*le))
           for ab,length in zip(dims,(r-l,b-t))]
    ratio=(sx[0]/sy[1],sx[1]/sy[0])
    units=(F(9,16),F(16,9)) if k&4 else (1,1)
    out.update(normalized_scales_xy=[list(map(float,x)) for x in (sx,sy)],
               relative_aspect_bounds=list(map(float,ratio)),
               handheld_pixel_aspect_xy=[float(x*units[0]/units[1]) for x in ratio])
    if not intersects(ratio,BAND):
        out['result']='aspect_mismatch'
    elif not ok:
        out['result']='layout_mismatch'
    elif all(BAND[0]<=x[0]<=x[1]<=BAND[1] for x in (sx,sy,ratio)):
        out['result']='geometry_candidate'
        out['upright_candidate']=k==0
    return out


if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__,allow_abbrev=False)
    cli.add_argument('measurements',type=Path)
    cli.add_argument('--geometry',type=Path)
    cli.add_argument('--geometry-sha256')
    args=cli.parse_args()
    try:
        need((args.geometry is None)==(args.geometry_sha256 is None))
        raw=sealed.read(args.measurements.absolute(),16384)
        report=None if args.geometry is None else sealed.parse(
            sealed.read(args.geometry.absolute(),65536),args.geometry_sha256)
        result=analyse(sealed.parse(raw),report)
        result.update(measurements_sha256=sealed.digest(raw),geometry_sha256=args.geometry_sha256)
        print(json.dumps(result,sort_keys=True,indent=2,allow_nan=False))
    except (ValueError,TypeError,KeyError,IndexError,ArithmeticError,OSError,RecursionError):
        cli.error('invalid geometry, missing digest, ambiguous panel or clipped measurement')
    if report is None or result['result']!='geometry_candidate':
        raise SystemExit(3)
    raise SystemExit(0 if result['upright_candidate'] else 4)
