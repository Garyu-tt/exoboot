"""Read the unedited private JPEG. Measure points only, no image output."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import re
import numpy as np

def require(ok, label):
    if not ok:
        raise ValueError(label)

def sha(b):
    return hashlib.sha256(b).hexdigest()

def green(path):
    raw = Path(path).read_bytes()
    require(sha(raw)=='d1e7865ed7bac1de265db21364c1adca6ef439532597432b70e9f1af936cec1d', 'source')
    b = subprocess.run([os.environ.get('FFMPEG','ffmpeg'),'-nostdin','-v','error',
                        '-noautorotate','-i','pipe:0','-frames:v','1','-pix_fmt','bgr24',
                        '-f','rawvideo','pipe:1'],input=raw,capture_output=True,check=True).stdout
    require(len(b)==1440*2560*3, 'dimensions')
    require(sha(b)=='ce014795b0ac294e651289a34687ccf1d811bd58bf5a0bbbc6fd774a2ca60ecd','decoder')
    return np.frombuffer(b,dtype=np.uint8).reshape((2560,1440,3))[:,:,1]

COLUMNS = (47,47,47,49,48,45,36,45,60,38,38,39,45,43,23,72,40,72,44,42,42,65,66,80,70,88,123)

def fit(x,y):
    x,y=np.array(x,float), np.array(y,float)
    slope, intercept=np.polyfit(x,y,1)
    return slope,intercept,y-(slope*x+intercept)

def edge(a, inverse, pos, begin, end, sign, t):
    image = a.T if inverse else a
    hits=[]
    for i in range(begin,end,6):
        j=round(pos(i))
        offsets=np.arange(-8,9)
        v=np.median(image[i-3:i+4,j+sign*offsets],axis=0)
        outer,inner=np.median(v[:4]),np.median(v[-4:])
        if inner-outer<18: continue
        level=outer+t*(inner-outer)
        cand=np.where((v[1:]>=level)&(v[:-1]<level))[0]
        if len(cand)!=1: continue
        k=cand[0]
        x=offsets[k]+(level-v[k])/(v[k+1]-v[k])
        if abs(x)<=6:
            hits.append((i+.5,j+.5+sign*x))
    p=np.array(hits)
    for i in range(2):
        m,k,e=fit(*p.T)
        p=p[abs(e)<1.9]
    require(len(p)>=30,'short edge')
    m,k,e=fit(*p.T)
    return np.array([m,-1,k] if inverse else [-1,m,k]),len(p),float(np.max(abs(e)))

def panel(a,t):
    l=edge(a,False,lambda y:280-.13*(y-1111),1133,1570,1,t)
    r=edge(a,False,lambda y:1180+.064*(y-1079),1100,1565,-1,t)
    top=edge(a,True,lambda x:1111-.035*(x-280),303,1156,1,t)
    bottom=edge(a,True,lambda x:1595+.003*(x-215),242,1183,-1,t)
    def cross(a,b):
        x,y,z=np.cross(a[0],b[0])
        return (x/z,y/z)
    return np.array([cross(l,top),cross(r,top),cross(r,bottom),cross(l,bottom)]),[(e[1],round(e[2],2)) for e in [l,top,r,bottom]]

def project(corners,xy):
    plane=np.array([[0,0],[1280,0],[1280,720],[0,720]])
    lhs=[]
    for (x,y),(u,v) in zip(corners,plane):
        lhs.extend([[x,y,1,0,0,0,-u*x,-u*y],[0,0,0,x,y,1,-v*x,-v*y]])
    h=np.append(np.linalg.solve(lhs,plane.ravel()),1).reshape(3,3)
    p=h@np.vstack([xy.T,np.ones(len(xy))])
    return p[0]/p[2],p[1]/p[2]

def points(a,threshold):
    y,x=np.nonzero(a[1070:1600,210:1218]>=threshold)
    return np.column_stack((x+210.5,y+1070.5))

def measure(x,y):
    # Find row gaps in the timestamp columns, without assuming the row count or pitch.
    m=(x>30)&(x<100)&(y>=0)&(y<700)
    hist=np.histogram(y[m],bins=np.arange(701))[0]
    h=np.convolve(hist,[1,1,1],mode='same')
    live=np.flatnonzero(h>=18)
    groups=np.split(live,np.flatnonzero(np.diff(live)>1)+1)
    groups=[g for g in groups if len(g)>=4]
    if len(groups)!=27:
        raise ValueError('inconclusive row separation')
    yy=[];xx=[]
    for group in groups:
        a,b=group[0],group[-1]+1
        center=np.median(y[m&(y>=a)&(y<b)])
        yy.append(center)
        r=x[(x>=0)&(x<1280)&(np.abs(y-center)<5.4)]
        # Exclude isolated reflections. Only regions with a sustained text density.
        runs=np.histogram(r,bins=np.arange(1281))[0]
        window=np.convolve(runs,np.ones(34),mode='valid')
        bounds=np.flatnonzero(window>=20)
        ix=bounds[-1]
        xx.append(float(np.max(r[(r>=ix)&(r<ix+34)])))
    sy,iy,ery=fit(range(len(yy)),yy)
    sx,ix,erx=fit(COLUMNS,xx)
    return (sx,ix,sy,iy,sx*2/sy),erx,ery,xx,yy

SERIAL='98536a0950ae96d7f4113a0bee3ad462e8ebbda46fc81a5587e35d4a43e2f688'
LINES='ebcd6c4c52871a10c7b002b1b954c856631291645e1bcc211bc81477162a1c78'


def check_serial(raw):
    require(sha(raw)==SERIAL, 'private serial prefix')
    first=raw.split(b'P1GPU-DMESG-BEGIN:',1)[0].splitlines()
    rows=[line for line in first if re.match(rb'^\[\s*\d+\.\d+\] ',line)
          and float(line.split(b']')[0][1:])>=195.954]
    rows.extend(line for line in raw.splitlines() if b'EXT4-fs (vda)' in line)
    require(sha(b'\n'.join(rows)+b'\n')==LINES and tuple(map(len,rows))==COLUMNS, 'row signature')
    require(all(re.fullmatch(rb'[ -~]+',line) for line in rows), 'non-ASCII row')


def stats(x,y):
    result,dx,dy,end,center=measure(x,y)
    sx,_,sy,_,ratio=result
    corr=np.corrcoef(COLUMNS,end)[0,1]
    reverse=np.corrcoef(COLUMNS,end[::-1])[0,1]
    require(corr>.995 and abs(reverse)<.5 and np.max(np.abs(dx))<4 and np.max(np.abs(dy))<2,
            'row order or landmark error')
    require(all(.95<=r<=1.05 for r in (sx/8,sy/16,ratio)), 'pitch or aspect mismatch')
    return dict(column_pitch=float(sx),row_pitch=float(sy),relative_scale=float(ratio),
                forward_correlation=float(corr),reverse_correlation=float(reverse),
                max_horizontal_residual=float(max(abs(dx))),max_vertical_residual=float(max(abs(dy))))


def result(a):
    rows=[]
    for level in (.35,.425,.5,.575,.65):
        corners,edges=panel(a,level)
        for green_min in (165,172,180,187,195):
            xy=project(corners,points(a,green_min))
            data=stats(*xy)
            rows.append(data)
            if level==.5 and green_min==180:
                standard=data
                baseline=corners
                counts=edges
    rounded=lambda v: round(float(v),6)
    return dict(schema='g10-console-pitch-v1',display=[1280,720],console=[160,45],
                assumed_cell=[8,16],start_guest_s='195.954103',last_guest_s='288.904711',
                columns=list(COLUMNS),serial_sha256=SERIAL,ordered_rows_lf_sha256=LINES,
                selected_camera_corners=baseline.round(3).tolist(),
                edge_samples_and_max_error_px=counts,
                baseline={k:rounded(v) for k,v in standard.items()},
                trials=len(rows),sensitivity={k:[rounded(f(r[k] for r in rows)) for f in (min,max)]
                                           for k in standard},
                console_pitch_compatible=True,readback_paired=False,window_verified=False,
                desktop_verified=False,guest_acceleration_verified=False)


if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__,allow_abbrev=False)
    cli.add_argument('photo',type=Path)
    cli.add_argument('--serial',type=Path)
    args=cli.parse_args()
    if args.serial:
        check_serial(args.serial.read_bytes())
    print(json.dumps(result(green(args.photo)),indent=2,allow_nan=False))
