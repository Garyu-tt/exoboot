#!/usr/bin/env python3
"""Measure a supplied private Switch Lite JPEG in memory. Emit numeric observations only."""
from pathlib import Path
import os,math,statistics,subprocess,hashlib,sys,json
file=Path(sys.argv[1])
def require(ok):
 if not ok: raise ValueError('image evidence')
def sha(b):return hashlib.sha256(b).hexdigest()
raw=file.read_bytes()
require(sha(raw)=='3b62587bc16e0604f076bf8c77b55429269f1b9f71e67e9a2c7d96bd23ddc7ff')
w,h=2016,1134
p=subprocess.run([os.getenv('FFMPEG','ffmpeg'),'-nostdin','-v','error','-noautorotate','-i',str(file),'-frames:v','1','-pix_fmt','bgr24','-f','rawvideo','pipe:1'],check=True,capture_output=True).stdout
require(len(p)==3*w*h and sha(p)=='c8c200e524658ed6376cb48896ae97e90d3498ca5d2995946e591efb6bb2576e')
def green(x,y):return p[3*(y*w+x)+1]
def rowmean(x,y):
 return sum(green(x,y+i) for i in range(-5,6))/11.
def colmean(x,y):
 return sum(green(x+i,y) for i in range(-5,6))/11.
def crossing(fun,a,b,level,up):
 values=[fun(i) for i in range(a,b+1)]
 choices=[(abs(q-p),a+i+.5+(level-p)/(q-p)) for i,(p,q) in enumerate(zip(values,values[1:]))
          if (p<=level<q if up else p>level>=q)]
 require(choices)
 return max(choices)[1]

def fit(points):
 slope,b=statistics.linear_regression(*zip(*points))
 errors=[y-slope*x-b for x,y in points]
 return slope,b,max(abs(e) for e in errors)

def intersect(v,h):
 m,b,_=v;n,d,_=h
 x=(b+m*d)/(1-m*n)
 return x,n*x+d

def inverse(corners):
 # Map camera coordinates to the 1280 by 720 handheld plane.
 (x0,y0),(x1,y1),(x2,y2),(x3,y3)=corners
 a,b=x1-x2,x3-x2
 c,d=y1-y2,y3-y2
 u,v=x0-x1+x2-x3,y0-y1+y2-y3
 g=(u*d-b*v)/(a*d-b*c); h=(a*v-c*u)/(a*d-b*c)
 def pos(x,y):
  a=x1-x0+g*(x1-x); b=x3-x0+h*(x3-x)
  c=y1-y0+g*(y1-y); d=y3-y0+h*(y3-y)
  u=x-x0;v=y-y0
  return 1280*(u*d-b*v)/(a*d-b*c),720*(a*v-c*u)/(a*d-b*c)
 for p,expected in zip(corners,[(0,0),(1280,0),(1280,720),(0,720)]):
  require(math.dist(pos(*p),expected)<1e-7)
 return pos

def measure(outer,inner):
 left=fit([(y+.5,crossing(lambda x:rowmean(x,y),498,548,outer,True)) for y in range(280,810,6)])
 right=fit([(y+.5,crossing(lambda x:rowmean(x,y),1528,1588,outer,False)) for y in range(280,810,6)])
 top=fit([(x+.5,crossing(lambda y:colmean(x,y),238,280,outer,True)) for x in range(550,1520,6)])
 bottom=fit([(x+.5,crossing(lambda y:colmean(x,y),812,872,outer,False)) for x in range(550,1520,6)])
 corners=[intersect(v,h) for v,h in [(left,top),(right,top),(right,bottom),(left,bottom)]]
 pos=inverse(corners)
 def vertical(a,b,ys,up,span):
  return statistics.median(pos(crossing(lambda x:sum(green(x,y+i) for i in range(-span,span+1))/(2*span+1),a,b,inner,up),y+.5)[0] for y in ys)
 def horizontal(a,b,xs,up):
  return statistics.median(pos(x+.5,crossing(lambda y:colmean(x,y),a,b,inner,up))[1] for x in xs)
 x0=vertical(972,987,range(528,545),False,5)
 x1=vertical(1064,1079,range(528,538),True,5)
 y0=horizontal(516,527,range(987,1066),False)
 y1=horizontal(546,557,range(987,1042),True)
 xn=vertical(1042,1054,range(545,549),True,2)
 yn=horizontal(537,548,range(1055,1065),True)
 require(x0<xn<x1 and y0<yn<y1)
 return dict(corners=corners,max_line_residual=max(k[2] for k in (left,right,top,bottom)),
  box=[x0,y0,x1,y1],width=x1-x0,height=y1-y0,ratio=(x1-x0)/(y1-y0),
  center=[(x0+x1)/2,(y0+y1)/2],notch_width=x1-xn,notch_height=y1-yn,
  notch_center=[(xn+x1)/2,(yn+y1)/2],offset=[(xn-x0)/2,(yn-y0)/2])
def report():
 central=measure(107,115)
 trials=[measure(a,b) for a in (90,100,107,115,125) for b in (100,108,115,122,130)]
 ranges={key:[min(s[key] for s in trials),max(s[key] for s in trials)]
         for key in ('width','height','ratio','notch_width','notch_height','max_line_residual')}
 dx,dy=central['offset']
 def old_dims(width,height):
  return height*16/9,width*9/16
 candidates={}
 for name,sign in [('same_axes',-1),('flip_y',1)]:
  predicted=(24*16/9,sign*24*9/16)
  candidates[name]=dict(expected=predicted,distance=math.dist(predicted,(dx,dy)))
 return dict(schema='g09-handheld-cursor-measurement-v1',jpeg_sha256=sha(raw),
             decoded_bgr24_sha256=sha(p),decoder_size=[w,h],handheld_size=[1280,720],
             green_thresholds=[107,115],central=central,threshold_trials=len(trials),ranges=ranges,
             square_ratio_for_crossed_axes=256/81,
             inverse_size_if_crossed=old_dims(central['width'],central['height']),
             inverse_notch_if_crossed=old_dims(central['notch_width'],central['notch_height']),
             predicted_if_top_left_16_in_64=candidates,paired_capture=False,
             window_marker_observed=False,mirror_proven=False,applied=False)

print(json.dumps(report(),indent=2,sort_keys=True))
