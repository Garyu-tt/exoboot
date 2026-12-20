#!/usr/bin/env python3
"""CPU-only cursor and scanout geometry. Inputs and outputs are numbers only."""
import argparse
from hashlib import sha256
import math
from pathlib import Path
import subprocess
import tempfile
import types


HERE = Path(__file__).resolve().parent
G8 = 'docs/evidence/p1-g08-native16-physical-20261220'


def need(condition):
    if not condition:
        raise ValueError('incompatible coordinates or source')


def checked(path, expected):
    data = path.read_bytes()
    need(not path.is_symlink() and sha256(data).hexdigest()==expected)
    return data.decode('ascii')


def build(exo,skr):
    root = exo/G8
    reviewer = root/'orientation/orientation_review.py'
    m = types.ModuleType('review')
    m.__file__ = str(reviewer)
    exec(compile(checked(reviewer,'c8c99e95713b09271072faf5536e9aa7ee9cfd678290d6ab746001030b3f565d'),
                 str(reviewer),'exec'),m.__dict__)
    geometry = m.analyzer(exo)
    tools = exo/'tools/p1'
    checked(skr/'source/virtio_gpu.c','b4ba3179ecce900a1de909cfc3fd9844d54204793c8a835857854d9311a4b3af')
    checked(skr/'tools/virgl/virtio_gpu_virgl.c','6e59ee8e4040ba68593ecb3ffa2d7a3790f6e34c813a085f78f988b1f5aa964a')
    source = checked(tools/'native-virgl-presenter.c',
                     '97fc14cbf53c85d4408ff8f53bb396b62a2c1e7aa9422c1ef2083c6794a51bef')
    generator = root/'coordinates/source_check.py'
    checked(generator,'aa9a04abbfae8452dd02609e0cdf254b4690f364c00bcf668d35fc7d02ad425d')
    stub = subprocess.check_output(['python3','-IB',generator,exo,skr],text=True)
    # Reuse the stock G08 function extraction and interpolation. The new
    # numeric stubs record both draw calls in one unmodified presenter branch.
    header = stub[:stub.index('typedef struct { int opaque; } NativeState;')]
    header += stub[stub.index('typedef struct { SkrVirglTexture'):stub.index('static float attr')]
    functions = stub[stub.index('static int valid_rect('):stub.index('/* Returns the RGB byte offset')]
    start = source.index('    if (s->scanout.texture) {',source.index('glViewport('))
    branch = source[start:source.index('    glDisableVertexAttribArray(0)',start)]
    code = (HERE/'cursor.c').read_text()
    for token,piece in [('G08_HEADER',header),('G08_FUNCTIONS',functions),('PRESENTER_BRANCH',branch)]:
        code = code.replace('/* '+token+' */',piece)
    with tempfile.TemporaryDirectory() as name:
        src,exe = Path(name)/'test.c',Path(name)/'probe'
        src.write_text(code)
        subprocess.run(['cc','-std=c11','-O1','-Wall','-Wextra','-Werror','-pedantic',
                        '-I'+str(tools),'-I'+str(skr/'include'),'-I'+str(skr/'tools/virgl'),
                        src,tools/'native-presenter-geometry.c','-lm','-o',exe],check=True)
        subprocess.run([exe],check=True)
    return geometry


def solve(a,b,c,d,e,f):
    det = a*d-b*c
    need(abs(det)>1e-10)
    return (e*d-b*f)/det,(a*f-e*c)/det


def spans(model,corners,tips):
    """Unproject four ink extrema into D-pad-left physical pixel coordinates."""
    need(len(corners)==len(tips)==8 and all(math.isfinite(v) for v in corners+tips))
    model.projector(99999,99999,corners)  # Verify clockwise convex screen boundary.
    x,y,a,b,c,d,e,f = corners
    g,h = solve(a-c,e-c,b-d,f-d,x-a+c-e,y-b+d-f)
    rectified = []
    for px,py in zip(tips[::2],tips[1::2]):
        u,v = solve(a-x+g*(a-px),e-x+h*(e-px),b-y+g*(b-py),f-y+h*(f-py),px-x,py-y)
        need(0<=u<=1 and 0<=v<=1)
        rectified.append((1280*u,720*v))
    w,h = [max(values)-min(values) for values in zip(*rectified)]
    need(min(w,h)>0)
    return w,h


def cases(model):
    # Perspective-skewed synthetic points with D-pad physically at the top.
    corners = [880,52,922,1548,64,1600,25,11]
    project = model.projector(1000,1650,corners)
    for xsize,ysize in ((64,64),(17,11)):
        for i in range(8):
            tips = []
            for dx,dy in [(-1,-1),(1,-1),(1,1),(-1,1)]:
                uv = model.unit_map(i,.5+dx*xsize/2560,.5+dy*ysize/1440)
                tips.extend(project(*uv))
            w,h = spans(model,corners,tips)
            predicted = (ysize*16/9,xsize*9/16) if i>=4 else (xsize,ysize)
            need(math.isclose(w,predicted[0]) and math.isclose(h,predicted[1]))
    print('PASS 8 normalized panel mappings for both square and asymmetric outlines')
    for outline,points in [([1]*8,tips),(corners,[0,0]+tips[2:]),(corners,[450,800]*4)]:
        try:
            spans(model,outline,points)
        except ValueError:
            continue
        raise ValueError('invalid numeric measurement was accepted')
    print('PASS reject degenerate corners, off-panel points and collapsed tips')
    for name,w,h in [('unit',64,64),('landscape-axis-swap',64*16/9,64*9/16),
                     ('portrait-axis-swap',64*9/16,64*16/9)]:
        print(f'{name} width={w:.4f} height={h:.4f} ratio={w/h:.6f} diagonal_deg={math.degrees(math.atan2(h,w)):.3f}')


if __name__=='__main__':
    p = argparse.ArgumentParser(description=__doc__,allow_abbrev=False)
    p.add_argument('--exoboot',type=Path,required=True)
    p.add_argument('--skrillex',type=Path,required=True)
    p.add_argument('--corners',nargs=8,type=float)
    p.add_argument('--tips',nargs=8,type=float)
    args = p.parse_args()
    need(bool(args.corners)==bool(args.tips))
    model = build(args.exoboot.resolve(),args.skrillex.resolve())
    cases(model)
    if args.corners:
        w,h = spans(model,args.corners,args.tips)
        print(f'handheld ink span={w:.3f}x{h:.3f} ratio={w/h:.4f} portrait ratio={h/w:.4f}')
