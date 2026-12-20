#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Compile checked presenter formatters and compare synthetic metadata. No image input."""
import hashlib
import itertools
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import types


HERE = Path(__file__).resolve().parent
V = HERE.parent
if not (V/'check_view.py').is_file():
    V = Path(os.environ['EXOBOOT_ROOT']).resolve()/'docs/evidence/p1-hoag-display-20261221/virtual'
PRESENTER = 'cd93b3c72289e71384d57f573ba1a045dd3d71a5d80859851edd53d88ebd33fc'
OLD = '720x1280:90'
MODES = {'720x1280:0:wide':0, '720x1280:0:wide-y':1}
PINS = {
    OLD: (1040,'fdbb834aa9efd8de741ffcfb0e60666f1116df6a17f2857148ea6fd03f0a8814'),
    '720x1280:0:wide': (1044,'95344f261eb5c32b875e54d88706c6f268d64132a94fcc4ad58956b252cfc0f1'),
    '720x1280:0:wide-y': (1046,'5693e18403d864f8a50b65c9b91aa8793bc124a651aac06b655dff6aa0eff76f'),
}


def need(condition, reason):
    if not condition:
        raise ValueError(reason)


def sha(b):
    return hashlib.sha256(b).hexdigest()


def module(path, pin):
    source = path.read_bytes()
    need(not path.is_symlink() and sha(source) == pin,path.name)
    m = types.ModuleType(path.stem)
    m.__file__ = str(path)
    exec(compile(source,str(path),'exec'),m.__dict__)
    return m


def prepare(d):
    review = module(V/'check_view.py','c052edb641a22c65d3d63a623c49c2b3634e2f55a3255e127b078aca870d25e7')
    cli = module(V/'review_cli.py','c282a7ff27432883971ec0d061725c1d329b0f56ab1f319107e417b4b38aae86')
    need(cli.PINS == PINS, 'CLI profile identities')
    plan = module(cli.BASE/'candidate.py','df692708cbc41ec2b08cc27ee2b58b304317ccdcd3450e8584b8c3c564d16844')
    baseline = plan.profile()
    need(len(baseline) == 30 and baseline[24] == '--gpu-output='+OLD, 'baseline')
    for mode,pin in PINS.items():
        words = baseline[:]
        words[24] = '--gpu-output='+mode
        data = b''.join(w.encode('ascii')+b'\0' for w in words)
        need((len(data),sha(data)) == pin, 'NUL argument vector')
    ref = review.prepare(d)
    review.read(ref.P1/'native-virgl-presenter.h',
                'ce1b79ed4cddeae6d19e61f47fe6df37434cd2053f4fe007a62725b44b4d70b7')
    rows = review.read(d/'native-virgl-presenter.c',PRESENTER).splitlines(keepends=True)
    # Exact inclusive lines in the reconstructed source. Exclude all pixel,
    # clock, signal, file publication, display and renderer operations.
    fragments = dict(types=[(29,59)], rect=[(266,269)], import_=[(260,262)],
                     init=[(466,473)], open=[(507,512)], configured=[(584,586)],
                     request=[(603,605)], frame=[(365,391)], size=[(98,98),(109,109)],
                     metadata=[(116,134)], complete=[(158,162)])
    for name,pieces in fragments.items():
        text = ''.join(''.join(rows[lo-1:hi]) for lo,hi in pieces)
        (d/(name.rstrip('_')+'.inc')).write_text(text,encoding='ascii')
    return ref


def expected(mode, flags, cropped, cause):
    """Independent expected bytes for the four synthetic presentations only."""
    need(mode in MODES and flags in (0,1) and cause in ('flush','scanout'), 'case')
    flip = MODES[mode]
    crop = [57,38,1280,720] if cropped else [0,0,1280,720]
    tw,th = (1399,811) if cropped else (1280,720)
    need(crop[0]+crop[2] <= tw and crop[1]+crop[3] <= th, 'bounds')
    summary = ' physical_panel_observed=false performance_measurement=false'
    lines = [
        f'view=hoag-virtual-v1 virtual=1280x720 flip_y={flip} filter=linear-full-nearest-crop',
        'open native=720x1280 guest=1280x720 rotation=0 vendor=NVIDIA Corporation '
        'renderer=NVIDIA Tegra X1 (rev B) (nvgpu)/integrated cpu_upload=0 readback=0',
        'capture=configured trigger=SIGUSR2 pid=73 rgba_bytes=3686400'+summary,
    ]
    counts = dict(resource=0,cursor=0,clear=0)
    for i,(kind,why) in enumerate([('clear','disable'),('resource','scanout'),
                                   ('cursor','cursor'),('resource',cause)],1):
        if i == 2:
            lines.append(f'import resource=4 texture=91 size={tw}x{th} format=1 flags={flags}')
        if i == 3:
            lines.extend(['capture=requested after_frame=2',
                          'import resource=5 texture=92 size=64x64 format=1 flags=1'])
        counts[kind] += 1
        seq = (1 << 32) + 3 + i
        lines.append(f'frame={i} producer={seq} consumer={seq} resource={4 if i>=2 else 0} '
                     f'cursor={5 if i>=3 else 0} readback={int(i==4)} kind={kind} cause={why} '
                     + ' '.join(f'{key}_frames={value}' for key,value in counts.items()))
    lines.append(f'capture=complete frame=4 resource=4 producer={seq} consumer={seq} '
                 'files=frame.ppm,frame.json'+summary)
    meta = dict(schema='p1-hoag-virtual-capture-v1',view=[1280,720],flip_y=flip,kind='resource',
                cause=cause,native_width=720,native_height=1280,rotation=0,
                resource_id=4,texture_id=91,cursor_resource_id=5,crop=crop,frame=4,
                resource_frame=2,producer=seq,consumer=seq,requested_after_frame=2,
                request_seen_monotonic=[123,987654321],confirmed_monotonic=[124,7654321],
                pixel_bytes=720*1280*3,format='P6 RGB8 top-left',capture_source='composed-back-buffer',
                capture_uploaded_pixels=False,physical_panel_observed=False,
                performance_measurement=False,presentation_confirmed=True)
    return b''.join(('native-presenter '+s+'\n').encode('ascii') for s in lines),meta


def validate(raw, case):
    # Exact comparison rejects duplicate JSON members, booleans in integer
    # positions, altered spacing, reordered log rows and missing terminators.
    prefix,meta = expected(*case)
    body = (json.dumps(meta,separators=(',',':'))+'\n').encode('ascii')
    need(len(body) < 1536 and raw == prefix+body,'unexpected synthetic output')
    return body


def rejected(raw, case):
    try:
        validate(raw,case)
    except ValueError:
        return 1
    raise ValueError('unexpected acceptance')


def negative(data):
    case = ('720x1280:0:wide',0,1,'flush')
    raw = data[case]
    changes = [
        (b'virtual=1280x720',b'virtual=720x1280'), (b'flip_y=0',b'flip_y=1'),
        (b'linear-full-nearest-crop',b'nearest'), (b'native=720x1280',b'native=1280x720'),
        (b'guest=1280x720',b'guest=720x1280'), (b'rotation=0',b'rotation=90'),
        (b'texture=91',b'texture=92'), (b'size=1399x811',b'size=1280x720'),
        (b'format=1 flags=0',b'format=1 flags=1'), (b'flags=0',b'flags=2'),
        (b'format=1',b'format=0'), (b'after_frame=2',b'after_frame=3'),
        (b'frame=3 producer=',b'frame=2 producer='), (b'kind=cursor',b'kind=resource'),
        (b'producer=4294967303',b'producer=7'), (b'consumer=4294967303',b'consumer=4294967302'),
        (b'readback=1',b'readback=0'), (b'resource_frames=2',b'resource_frames=1'),
        (b'complete frame=4',b'complete frame=3'),
        (b'p1-hoag-virtual-capture-v1',b'p1-composed-resource-capture-v1'),
        (b'"view":[1280,720],',b''), (b'"flip_y":0',b'"flip_y":false'),
        (b'"flip_y":0',b'"flip_y":0,"flip_y":0'), (b'"rotation":0',b'"rotation":90'),
        (b'"crop":[57,38',b'"crop":[120,38'), (b'"texture_id":91',b'"texture_id":92'),
        (b'"resource_frame":2',b'"resource_frame":3'),
        (b'"confirmed_monotonic":[124',b'"confirmed_monotonic":[122'),
        (b'"pixel_bytes":2764800',b'"pixel_bytes":3686400'),
        (b'"physical_panel_observed":false',b'"physical_panel_observed":true'),
    ]
    count = 0
    for old,new in changes:
        need(old in raw,'mutation fixture')
        count += rejected(raw.replace(old,new,1),case)
    first,rest = raw.split(b'\n',1)
    for bad in (rest,first+b'\n'+raw,raw[:-1],raw+b'\n'):
        count += rejected(bad,case)
    # A coherent historical shape also fails. This is a synthetic control,
    # not a trace from the G09 diagnostic.
    legacy = rest.replace(b'rotation=0',b'rotation=90',1).replace(b'"rotation":0',b'"rotation":90',1)
    legacy = legacy.replace(b'"view":[1280,720],"flip_y":0,',b'',1)
    legacy = legacy.replace(b'p1-hoag-virtual-capture-v1',b'p1-composed-resource-capture-v1',1)
    count += rejected(legacy,case)
    # A legitimate opposite variant, crop, cause or source storage convention
    # is still wrong if paired with this independent fixture description.
    for other,content in data.items():
        if other != case:
            count += rejected(content,case)
    return count


def main():
    sys.dont_write_bytecode = True
    builds = [('gcc',[],[]),('clang',[],[]),
              ('aarch64-linux-gnu-gcc',['-static'],['qemu-aarch64','-cpu','cortex-a57'])]
    with tempfile.TemporaryDirectory(dir=HERE) as name:
        d = Path(name).resolve()
        ref = prepare(d)
        print('synthetic formatter only presenter_sha256='+PRESENTER)
        for cc,extra,emu in builds:
            exe = d/'probe'
            subprocess.run([cc,'-std=c11','-O2','-Wall','-Wextra','-Wformat=2','-Werror','-pedantic',
                            '-I',d,'-I',V,'-I',ref.P1,'-I',ref.SKR/'tools/virgl',
                            '-I',ref.SKR/'include',*extra,HERE/'probe.c','-o',exe],check=True,
                           cwd=d,env=dict(os.environ,TMPDIR=name))
            def invoke(case):
                return subprocess.run([*emu,exe,*map(str,case)],cwd=d,capture_output=True,timeout=10)
            data, bodies = {}, {}
            for case in itertools.product(MODES,(0,1),(0,1),('scanout','flush')):
                r = invoke(case)
                need(r.returncode == 0 and not r.stderr,'format')
                data[case] = r.stdout
                bodies[case] = validate(r.stdout,case)
            for mode,crop,cause in itertools.product(MODES,(0,1),('scanout','flush')):
                zero,one = (mode,0,crop,cause),(mode,1,crop,cause)
                need(bodies[zero] == bodies[one] and data[zero] != data[one], 'flags are import-only')
            invalid = [OLD,'1280x720:0','720x1280:0','720x1280:90:wide','720x1280:0:wide-Y']
            for mode in invalid:
                r = invoke((mode,0,0,'flush'))
                need(r.returncode == 2 and not r.stdout and not r.stderr,'unknown profile')
            fingerprint = sha(b''.join(data.values()))
            need(fingerprint == 'da1b6da06c91fcbabc359352b9ecc60fc5dd997df74827ede4835677ffeba9c2',
                 'synthetic records drifted')
            refusals = negative(data)
            need((len(data),len(invalid),refusals) == (16,5,50), 'coverage drift')
            print(cc,'cases='+str(len(data)),'wrong_profiles='+str(len(invalid)),
                  'wrong_metadata='+str(refusals),'sha256='+fingerprint)


if __name__ == '__main__':
    main()
