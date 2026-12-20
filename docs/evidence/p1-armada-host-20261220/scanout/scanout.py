#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Compare supplied host metadata. No DRM, EGL, display, device or network access."""
import argparse
from fractions import Fraction
import hashlib
import json
from pathlib import Path
import re

U32 = (1 << 32) - 1
FIXED = 1 << 16
ANGLES = (0, 90, 180, 270)
ENUMS = {f'rotate-{a}' for a in ANGLES} | {'reflect-x', 'reflect-y'}


def check(condition):
    if not condition:
        raise ValueError('inconsistent scanout metadata')


def fields(obj, names):
    check(type(obj) is dict and obj.keys() <= set(names.split()))


def number(x, low=0, high=U32):
    check(x is None or (type(x) is int and low <= x <= high))
    return x


def pair(size, low=1):
    if size is not None:
        check(type(size) is list and len(size) == 2)
        for v in size:
            check(number(v, low) is not None)
    return size


def fixed(v):
    return str(Fraction(v, FIXED))


def angle(plane):
    raw = number(plane.get('rotation'), 1, (1 << 64)-1)
    mapping = plane.get('rotation_bits')
    if mapping is None:
        return None
    check(type(mapping) is dict and mapping and mapping.keys() <= ENUMS)
    for bit in mapping.values():
        check(number(bit, 0, 63) is not None)
    check(len(mapping) == len(set(mapping.values())))
    if raw is None:
        return None
    # Bitmask enums advertise bit indices, not the already shifted masks.
    chosen = {name for name,bit in mapping.items() if raw & (1 << bit)}
    check(sum(1 << mapping[name] for name in chosen) == raw)
    rotations = [a for a in ANGLES if f'rotate-{a}' in chosen]
    check(len(rotations) == 1)
    return dict(rotate=rotations[0], reflect_x='reflect-x' in chosen,
                reflect_y='reflect-y' in chosen)


def geometry(state):
    fields(state, 'device connector crtc plane framebuffer layer surface')
    device = pair(state.get('device'), 0)
    surface = pair(state.get('surface'))
    objects = {}
    for key, names in (
        ('connector','id connected CRTC_ID'), ('crtc','id ACTIVE mode'),
        ('plane','id CRTC_ID FB_ID SRC_X SRC_Y SRC_W SRC_H CRTC_X CRTC_Y CRTC_W CRTC_H rotation rotation_bits'),
        ('framebuffer','id size pitch0'), ('layer','device crtc plane')):
        value = state.get(key)
        objects[key] = {} if value is None else value
        fields(objects[key], names)
    conn, crtc, p, fb, layer = objects.values()
    connected = conn.get('connected')
    check(connected is None or type(connected) is bool)
    enabled = number(crtc.get('ACTIVE'), 0, 1)
    mode = pair(crtc.get('mode'))
    fb_size = pair(fb.get('size'))
    pitch = number(fb.get('pitch0'), 1)
    ids = [number(x.get('id'), 1) for x in (conn,crtc,p)]
    check(len(set(ids) - {None}) == sum(v is not None for v in ids))
    refs = [number(x.get('CRTC_ID')) for x in (conn,p)]
    fb_id = number(p.get('FB_ID'))
    if fb:
        check(fb_id and number(fb.get('id'), 1) == fb_id)
    if ids[1]:
        check(all(ref in (None,0,ids[1]) for ref in refs))
    linked = None
    if layer:
        dev = pair(layer.get('device'), 0)
        lcrtc = number(layer.get('crtc'), 1)
        lplane = number(layer.get('plane'), 1)
        for a,b in ((dev,device),(lcrtc,ids[1]),(lplane,ids[2])):
            check(a is None or b is None or a == b)
        # An output layer that names only a CRTC cannot identify its plane.
        if None not in (dev,device,lplane,ids[2]):
            linked = True
    if connected is False or enabled == 0 or 0 in refs or fb_id == 0:
        active = False
    elif device and None not in [connected,enabled,*ids,*refs,fb_id]:
        active = True
    else:
        active = None
    origin = [number(p.get('SRC_'+a)) for a in 'XY']
    extent = [number(p.get('SRC_'+a)) for a in 'WH']
    offset = [number(p.get('CRTC_'+a), -(1 << 31), (1 << 31)-1) for a in 'XY']
    size = [number(p.get('CRTC_'+a)) for a in 'WH']
    rotation = angle(p)
    out = dict(surface_query=surface, active_path=active, mode=mode,
               framebuffer_size=fb_size, framebuffer_pitch0=pitch, layer_matches_plane=linked,
               src_xywh=None, dst_xywh=None, plane_transform=None, source_axis_scale=None,
               destination_inside_mode=None, source_inside_framebuffer=None,
               framebuffer_size_equals_surface=None)
    if active is not True:
        return out
    check(0 not in extent + size)
    if None not in origin + extent:
        out['src_xywh'] = [fixed(v) for v in origin+extent]
        if fb_size:
            check(all(x+w <= bound*FIXED for x,w,bound in zip(origin,extent,fb_size)))
            out['source_inside_framebuffer'] = True
    if None not in offset + size:
        out['dst_xywh'] = offset + size
        if mode:
            out['destination_inside_mode'] = all(x >= 0 and x+w <= bound
                                                 for x,w,bound in zip(offset,size,mode))
    if linked and surface and fb_size:
        out['framebuffer_size_equals_surface'] = fb_size == surface
    out['plane_transform'] = rotation
    if rotation is not None and None not in extent + size:
        swap = rotation['rotate'] in (90,270)
        w,h = size[::-1] if swap else size
        sx,sy = Fraction(FIXED*w,extent[0]), Fraction(FIXED*h,extent[1])
        out['source_axis_scale'] = dict(x_to='Y' if swap else 'X', y_to='X' if swap else 'Y',
                                        x=str(sx), y=str(sy), anisotropic=sx!=sy)
    return out


def evaluate(data):
    fields(data,'schema origin native_open guest presenter_rotation_cw fb0 fbcon_rotate reads')
    check(data['schema'] == 'p1-host-scanout-v1' and
          data['origin'] in ('public-summary','synthetic','supplied'))
    native, guest = pair(data.get('native_open')),pair(data.get('guest'))
    cw = number(data.get('presenter_rotation_cw'))
    check(cw is None or cw in ANGLES)
    if native and guest and cw is not None:
        check(guest == (native[::-1] if cw in (90,270) else native))
    fb = data.get('fb0')
    if fb is not None:
        fields(fb,'mode virtual_size stride bits_per_pixel rotate')
        if fb.get('mode') is not None:
            check(re.fullmatch(r'[A-Z]:[1-9]\d{0,4}x[1-9]\d{0,4}[ip]-[1-9]\d{0,3}',
                               fb['mode'], flags=re.ASCII))
        pair(fb.get('virtual_size'), 0)
        number(fb.get('stride'))
        number(fb.get('bits_per_pixel'), 1, 128)
        number(fb.get('rotate'),0,3)
    reads = data.get('reads')
    if reads is None:
        state = geometry({})
    else:
        check(type(reads) is list and len(reads) == 2)
        a,b = map(geometry,reads)
        check(a==b and reads[0]==reads[1])
        state = a
    return dict(origin=data['origin'],native_at_open=native,guest=guest,presenter_rotation_cw=cw,
                fb0=fb,fbcon_rotate=number(data.get('fbcon_rotate'),0,3),
                two_matching_reads=reads is not None, **state, atomic_snapshot=False,
                dma_buffer_identity_verified=False, panel_transform_verified=False)


def unique(items):
    result = dict(items)
    check(len(items)==len(result))
    return result


def decode(raw):
    check(type(raw) is bytes and 0 < len(raw) <= 16384)
    data = json.loads(raw.decode('ascii'), object_pairs_hook=unique)
    report = evaluate(data)
    report['source_sha256'] = hashlib.sha256(raw).hexdigest()
    return report


def cli():
    p = argparse.ArgumentParser(description=__doc__,allow_abbrev=False)
    p.add_argument('input',type=Path)
    p.add_argument('--sha256',required=True)
    opt = p.parse_args()
    try:
        check(not opt.input.is_symlink() and opt.input.is_file())
        with opt.input.open('rb') as f:
            raw = f.read(16385)
        report = decode(raw)
        check(report['source_sha256'] == opt.sha256)
    except (OSError,ValueError,TypeError,KeyError,RecursionError):
        print('{"valid":false}')
        return 2
    print(json.dumps(dict(valid=True,**report),sort_keys=True,indent=2))
    return 0


if __name__ == '__main__':
    raise SystemExit(cli())
