from pathlib import Path
import json, hashlib, sys
if len(sys.argv) != 2:
 raise SystemExit('usage: analyze_g01_orientation.py /path/to/archived/frame.ppm')
data=Path(sys.argv[1]).read_bytes()
magic,wh,maxval,pixels=data.split(bytes([10]),3)
w,h=map(int,wh.split())
assert magic==b'P6' and maxval==b'255' and len(pixels)==w*h*3
assert hashlib.sha256(data).hexdigest()=='7677f26fb783deb4dac9247f684a0b6612751255e5d941892d826f23dcbe7a80'
bright=[(i%w,i//w) for i,(r,g,b) in enumerate(zip(pixels[::3],pixels[1::3],pixels[2::3])) if min(r,g,b)>180]
transforms={'inverse90':lambda x,y:(y,w-1-x),'inverse270':lambda x,y:(h-1-y,x),'transpose':lambda x,y:(y,x),'anti_transpose':lambda x,y:(h-1-y,w-1-x)}
for name,t in transforms.items():
 points=[t(x,y) for x,y in bright]
 bands={}
 for x,y in points: bands.setdefault(y,[]).append(x)
 runs=[]
 for y in sorted(bands):
  if not runs or y>runs[-1][-1]+1:runs.append([])
  runs[-1].append(y)
 out=[]
 for run in runs:
  a=[x for y in run for x in bands[y]]
  out.append([run[0],run[-1],min(a),max(a),len(a)])
 print(name,json.dumps(out,separators=(',',':')))
