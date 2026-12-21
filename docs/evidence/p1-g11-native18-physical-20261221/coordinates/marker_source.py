#!/usr/bin/env python3
"""Offline virtual Xorg marker check on a sealed, top-first 720x1280 P6."""
import argparse
from functools import lru_cache
import hashlib
import json
from pathlib import Path
import re
import struct
import zlib

FONT = '34df45302c6f25030ef0f0b523e3a76e60a14d75fab78c09b535d46212c24ef7'
PCF = '6f1bc71fb2fd55b70b07a6d59df6ee5a2bb8bd3e052b6f08925db54fed65b339'
PREFIX = 'G02 original Ubuntu Xorg / virtio_gpu  '
HEX = '0123456789abcdef'
P6 = b'P6\n720 1280\n255\n'
SIZE = len(P6) + 720*1280*3
BG = (16, 32, 64)
TOL = 3
NAMES = ('upright', 'mirror_left_right', 'mirror_top_bottom', 'rotate180',
         'transpose', 'cw90', 'ccw90', 'anti_transpose')
EXPECTED = {'wide': 0, 'wide-y': 2}


def sha(b):
    return hashlib.sha256(b).hexdigest()


def require(ok):
    if not ok:
        raise ValueError('incompatible marker input')


def read(path, size):
    require(not path.is_symlink() and path.is_file() and path.stat().st_size == size)
    with path.open('rb') as f:
        data = f.read(size+1)
    require(len(data) == size)
    return data


def glyphs(source):
    """Same original fixed PCF descriptor as G03, including every hex digit."""
    require(sha(source) == FONT)
    data = zlib.decompress(source[0x27120:], 31)
    require(sha(data) == PCF)
    tables = {t: (fmt, off) for t, fmt, _, off in struct.iter_unpack('<4I', data[8:152])}
    require(tables[8] == (2, 1992) and tables[32] == (2, 15628))
    font = {}
    for ch in set(PREFIX+HEX):
        i = struct.unpack_from('<H', data, 15642+2*ord(ch))[0]
        start = 2908+struct.unpack_from('<I', data, 2000+4*i)[0]
        font[ch] = tuple(bytes((v >> j) & 1 for j in range(6))
                         for v in data[start:start+52:4])
    return font


def rows(font, text):
    return tuple(b''.join(r) for r in zip(*(font[c] for c in text)))


def phase(mode, x, y):
    # Integral translations of (16,9) guest pixels move (9,16) producer
    # samples. A legacy axis swap gives 1:1 coverage.
    if mode == 'unit':
        return x, y, 0, 0
    return x//16*9, y//9*16, x % 16, y % 9


@lru_cache(maxsize=256)
def taps(mode, origin, length, horizontal, pad):
    # Coordinates are relative to the integer source cell. Restrict the
    # sample footprint to the interval. pad allows one blue guard texel.
    q, p = (1, 1) if mode == 'unit' else ((16, 9) if horizontal else (9, 16))
    out = []
    for k in range((origin-pad)*p//q-1, (origin+length+pad)*p//q+2):
        if mode == 'linear':
            a, f = divmod((2*k+1)*q-p, 2*p)
            a -= origin
            b, s = a+1, 2*p
        else:
            a = b = (2*k+1)*q//(2*p)-origin
            s, f = 1, 0
        if -pad <= a and b < length+pad:
            out.append((k, a+pad, b+pad, s-f, f))
    return tuple(out)


def raster(mask, mode, xp, yp, pad=0):
    """Project the stock binary mask into exact ideal RGB8 sample values."""
    xs = taps(mode, xp, len(mask[0]), True, pad)
    ys = taps(mode, yp, len(mask), False, pad)
    if pad:
        empty = bytes(len(mask[0])+2)
        mask = (empty, *(b'\0'+r+b'\0' for r in mask), empty)
    unit = 18*32 if mode == 'linear' else 1
    colors = palette(unit)
    for j, a, b, wa, wb in ys:
        u, v = mask[a], mask[b]
        for i, l, r, wl, wr in xs:
            n = wa*(wl*u[l]+wr*u[r])+wb*(wl*v[l]+wr*v[r])
            yield i, j, colors[n]


@lru_cache(maxsize=2)
def palette(unit):
    return tuple(tuple(c+((255-c)*n+unit//2)//unit for c in BG) for n in range(unit+1))


@lru_cache(maxsize=300)
def probes(mask, mode, xp, yp):
    # Small exact rejection gate only. No score or isolated probe accepts a line.
    grid = list(raster(mask, mode, xp, yp))
    bright = sorted(grid, key=lambda a: a[2][0], reverse=True)
    return (bright[0], grid[0], bright[2], bright[4], bright[7], bright[11])


def layout(code):
    base = 3*((719 if code & 1 else 0)+(1279*720 if code & 2 else 0))
    dx, dy = (-3 if code & 1 else 3), (-2160 if code & 2 else 2160)
    return (base, dy, dx) if code & 4 else (base, dx, dy)


def same(rgb, base, dx, dy, samples):
    for i, j, color in samples:
        pos = base+i*dx+j*dy
        if (abs(rgb[pos]-color[0]) > TOL or abs(rgb[pos+1]-color[1]) > TOL
                or abs(rgb[pos+2]-color[2]) > TOL):
            return False
    return True


def prefix_candidates(rgb, font, mode):
    short, full = rows(font, PREFIX[:3]), rows(font, PREFIX)
    codes = range(4, 8) if mode == 'unit' else range(4)
    axes = [(code, *layout(code)) for code in codes]
    for y in range(40, 170):
        for x in range(40, 137):
            left, top, xp, yp = phase(mode, x, y)
            gate = probes(short, mode, xp, yp)
            for code, base, dx, dy in axes:
                pos = base+left*dx+top*dy
                if same(rgb, pos, dx, dy, gate) and same(
                        rgb, pos, dx, dy, raster(full, mode, xp, yp)):
                    yield code, x, y, mode


def decode(rgb, font, nonce, candidate):
    code, x, y, mode = candidate
    base, dx, dy = layout(code)
    text = PREFIX
    ambiguous = 0
    for index in range(32):
        px = x+6*(len(PREFIX)+index)
        left, top, xp, yp = phase(mode, px, y)
        pos = base+left*dx+top*dy
        choices = [c for c in HEX if same(rgb, pos, dx, dy, raster(font[c], mode, xp, yp))]
        if not choices:
            return 'nonce_unreadable', 0
        if len(choices) > 1:
            ambiguous += 1
        text += choices[0]
    if ambiguous:
        return 'ambiguous_nonce', ambiguous
    left, top, xp, yp = phase(mode, x, y)
    # Recheck the whole line including transitions between letters and
    # between prefix and nonce. Isolated digit tests lack those samples.
    expected = list(raster(rows(font, text), mode, xp, yp, pad=1))
    if not same(rgb, base+left*dx+top*dy, dx, dy, expected):
        return 'incomplete_line', 0
    return ('complete' if text == PREFIX+nonce else 'wrong_nonce'), len(expected)


def analyze(ppm, source, nonce, *, texture, crop, flags, expected='wide-y'):
    require(type(ppm) is bytes and len(ppm) == SIZE and ppm.startswith(P6))
    require(isinstance(nonce, str) and re.fullmatch('[a-f0-9]{32}', nonce))
    require(expected in EXPECTED and type(flags) is int and flags in (0, 1))
    tw, th = texture
    l, t, w, h = crop
    require(all(type(k) is int for k in (tw, th, l, t, w, h)) and
            (w, h) == (1280, 720) and 0 <= l <= tw-w and 0 <= t <= th-h
            and max(tw, th) <= 16384)
    mode = 'linear' if (tw, th) == (w, h) else 'nearest'
    font = glyphs(source)
    rgb = memoryview(ppm)[len(P6):]
    out = dict(schema='virtual-marker-geometry-v1', frame_sha256=sha(ppm),
               font_sha256=FONT, nonce_sha256=sha(nonce.encode('ascii')),
               texture_size=[tw, th], crop=[l, t, w, h], y_0_top=bool(flags),
               expected=expected, expected_filter=mode, tolerance_rgb8=TOL,
               marker_verified=False, interval_verified=False,
               physical_panel_confirmed=False, guest_3d_confirmed=False)
    found = None
    for path in (mode, 'unit'):
        for candidate in prefix_candidates(rgb, font, path):
            if found:
                return dict(out, result='multiple_prefixes')
            found = candidate
    if not found:
        return dict(out, result='no_complete_prefix')
    code, x, y, path = found
    result, count = decode(rgb, font, nonce, found)
    if result == 'ambiguous_nonce':
        return dict(out, result=result, ambiguous_digits=count)
    if result != 'complete':
        return dict(out, result=result)
    match = code == EXPECTED[expected]
    anchors = [(x, y), (x+425, y), (x, y+12)]
    def center(i, j):
        a = (i+0.5)*(1 if code & 4 else 9/16)
        b = (j+0.5)*(1 if code & 4 else 16/9)
        if code & 4:
            a, b = b, a
        return [720-a if code & 1 else a, 1280-b if code & 2 else b]
    return dict(out, result='matched' if match else 'different_orientation',
                marker_verified=True, matches_requested_orientation=match,
                guest_to_native=NAMES[code], raster_model=path,
                parity=(-1 if bin(code).count('1') % 2 else 1),
                cells=71, unique_nonce_digits=32, text_origin=[x, y],
                samples_checked=count, ink_positions=sum(map(sum, rows(font, PREFIX+nonce))),
                nonce_ink_positions=sum(map(sum, rows(font, nonce))),
                anchor_order='glyph box TL TR BL', guest_indices=anchors,
                logical_storage_indices=[[l+i, th-1-t-j if flags else t+j] for i, j in anchors],
                projected_centers_xy=[center(i, j) for i, j in anchors])


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('ppm', type=Path)
    parser.add_argument('stock_font_library', type=Path)
    parser.add_argument('--ppm-sha256', required=True)
    parser.add_argument('--nonce', required=True)
    parser.add_argument('--texture', nargs=2, type=int, required=True)
    parser.add_argument('--crop', nargs=4, type=int, required=True)
    parser.add_argument('--flags', type=int, required=True)
    parser.add_argument('--expected', choices=EXPECTED, default='wide-y')
    args = parser.parse_args()
    try:
        ppm = read(args.ppm, SIZE)
        require(sha(ppm) == args.ppm_sha256)
        result = analyze(ppm, read(args.stock_font_library, 182152), args.nonce,
                         texture=args.texture, crop=args.crop, flags=args.flags,
                         expected=args.expected)
    except (OSError, ValueError, TypeError):
        result = dict(result='invalid_input', marker_verified=False,
                      interval_verified=False, physical_panel_confirmed=False,
                      guest_3d_confirmed=False)
    print(json.dumps(result, indent=2, sort_keys=True))
    return {'matched': 0, 'different_orientation': 3}.get(result['result'], 2)


if __name__ == '__main__':
    raise SystemExit(main())
