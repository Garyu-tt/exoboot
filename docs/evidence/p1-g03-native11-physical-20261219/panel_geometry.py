#!/usr/bin/env python3
"""Offline geometry only. Read a composed P6, original glyph source and optional P6 photo."""
import argparse
import hashlib
import json
import math
from pathlib import Path
import re
import struct
import zlib

G01_SHA = '7677f26fb783deb4dac9247f684a0b6612751255e5d941892d826f23dcbe7a80'
ELF_SHA = 'f883f62f6ac4bc06f4e295f74f16fccf10eece84c249aee772b4297a70ddf390'
LIB_SHA = '34df45302c6f25030ef0f0b523e3a76e60a14d75fab78c09b535d46212c24ef7'
G01 = ('G01  ORIGINAL X86 LINUX GUEST', '', 'nonce 35d32ade3c254a2f29d608ff6499a0e7',
       'phase A', '', 'Ubuntu 6.8.0-151-generic / virtio_gpu / fbcon')
XMSG = 'G02 original Ubuntu Xorg / virtio_gpu  07bb8ffa632a4356a37262f90aea9920'
# Native portrait -> logical landscape. Bits 0 and 1 mirror X and Y after ccw90.
TRANSFORMS = ('ccw90', 'anti_transpose', 'transpose', 'cw90')
# These eight hypotheses are normalized at the physical LCD edges. Bit 2
# swaps axes first, then bits 0/1 reflect the output X/Y coordinates. On a
# nonsquare panel an axis swap can change the pixel aspect ratio.
PANEL = ('upright', 'mirror_left_right', 'mirror_top_bottom', 'rotate180',
         'transpose', 'cw90', 'ccw90', 'anti_transpose')


def unit_map(code, u, v):
    if code & 4:
        u, v = v, u
    return (1-u if code & 1 else u, 1-v if code & 2 else v)


def compose(first, second):
    """Apply first then second. A second swap exchanges the earlier reflections."""
    if second & 4:
        first = (first & 4) | ((first & 1) << 1) | ((first & 2) >> 1)
    return first ^ second


def require(condition, reason):
    if not condition:
        raise ValueError(reason)


def sha(buf):
    return hashlib.sha256(buf).hexdigest()


def ppm(data):
    m = re.match(rb'P6\n([1-9][0-9]{0,4}) ([1-9][0-9]{0,4})\n255\n', data)
    require(m, 'expected a canonical P6 RGB8 header')
    w, h = map(int, m.groups())
    require(w*h <= 50_000_000 and len(data)-m.end() == w*h*3, 'bad raster size')
    return w, h, data[m.end():]


def glyphs(source, g01):
    """Derive ink from the sealed original binaries, independently of captured pixels."""
    if g01:
        require(sha(source) == ELF_SHA, 'unexpected Ubuntu ELF')
        # .rodata virtual address minus file offset, Ubuntu 6.8.0-151-generic.
        base = 0xffffffff82600000 - 0x01800000
        name = base + source.index(b'VGA8x16\0')
        desc = source.index(struct.pack('<Q', name))
        w, h, n, addr = struct.unpack_from('<III4xQ', source, desc+8)
        require((w, h, n, addr-base) == (8, 16, 256, 0x18afee0), 'font descriptor')
        font = source[addr-base:addr-base+n*h]
        return {ch: [bytes((row >> (7-x)) & 1 for x in range(w))
                     for row in font[ord(ch)*h:(ord(ch)+1)*h]] for ch in set(''.join(G01))}
    require(sha(source) == LIB_SHA, 'unexpected stock libXfont2')
    # Stock builtin fixed alias, PCF bitmaps padded to 4 bytes, LSB first.
    pcf = zlib.decompress(source[0x27120:], 31)
    require(sha(pcf) == '6f1bc71fb2fd55b70b07a6d59df6ee5a2bb8bd3e052b6f08925db54fed65b339',
            'unexpected builtin 6x13-ISO8859-1')
    tables = {t: (fmt, off) for t, fmt, _, off in struct.iter_unpack('<4I', pcf[8:152])}
    require(tables[8] == (2, 1992) and tables[32] == (2, 15628), 'PCF format')
    out = {}
    for ch in set(XMSG):
        idx = struct.unpack_from('<H', pcf, 15628+14+2*ord(ch))[0]
        offset = struct.unpack_from('<I', pcf, 1992+8+4*idx)[0]
        start = 1992+8+4*223+16+offset
        out[ch] = [bytes((row >> x) & 1 for x in range(6))
                   for row in pcf[start:start+52:4]]
    return out


def text_rows(font, line):
    return [b''.join(row) for row in zip(*(font[c] for c in line))]


def native_index(x, y, transform):
    col = y if transform & 2 else 719-y
    row = 1279-x if transform & 1 else x
    return (row*720+col)*3


def g01_check(rgb, font):
    white = {i for i in range(0, len(rgb), 3) if rgb[i:i+3] == b'\xff'*3}
    rows = [(0, 16*j+y, row, j == 2, 6*8)
            for j, line in enumerate(G01) for y, row in enumerate(text_rows(font, line))]
    mismatches = {}
    for i, transform in enumerate(TRANSFORMS):
        expected = {native_index(x, y, i) for _, y, row, _, _ in rows
                    for x, bit in enumerate(row) if bit}
        mismatches[transform] = len(white ^ expected)
    require(mismatches['ccw90'] == 0 and len(white) == 3317, 'G01 glyph mismatch')
    require(all(rgb[k:k+3] == b'\xaa'*3 for k in
                (native_index(x, y, 0) for y in (110, 111) for x in range(8))), 'G01 cursor')
    return 0, rows, dict(cells=sum(map(len, G01)), ink_pixels=len(white),
                         white_pixel_mismatches=mismatches, cursor_pixels=16)


def x_check(rgb, font):
    """Search the requested window for all glyphs including the full nonce."""
    pattern = text_rows(font, XMSG)
    key = max(range(len(pattern)), key=lambda y: sum(pattern[y]))
    matches = []
    for i in range(4):
        scan = []
        blue = 0
        for y in range(40, 182):
            bits = bytearray()
            for x in range(40, 562):
                p = native_index(x, y, i)
                r, g, b = rgb[p:p+3]
                bits.append(min(r, g, b) > 180)
                blue += abs(r-16) <= 5 and abs(g-32) <= 5 and abs(b-64) <= 5
            scan.append(bits)
        for y in range(len(scan)-len(pattern)+1):
            row = scan[y+key]
            x = row.find(pattern[key])
            while x >= 0:
                if all(scan[y+t].startswith(bits, x) for t, bits in enumerate(pattern)):
                    matches.append((i, x+40, y+40, blue))
                x = row.find(pattern[key], x+1)
    require(len(matches) == 1, 'no unique complete stock 6x13 xmessage glyph match')
    i, x, y, blue = matches[0]
    rows = [(x, y+t, row, True, 6*(len(XMSG)-32)) for t, row in enumerate(pattern)]
    return i, rows, dict(cells=len(XMSG), ink_pixels=sum(map(sum, pattern)),
                         text_origin=[x, y], window_blue_pixels=blue)


def projector(w, h, corners):
    """Map unit square to four physical panel edges TL TR BR BL in photo pixels."""
    pts = list(zip(corners[::2], corners[1::2]))
    require(len(corners) == 8 and all(0 <= x <= w and 0 <= y <= h for x, y in pts),
            'invalid panel corners')
    for i, (x, y) in enumerate(pts):
        u, v = pts[i-1]
        a, b = pts[(i+1) % 4]
        require((x-u)*(b-y) - (y-v)*(a-x) > 1, 'need clockwise convex corners')
    (x, y), (a, b), (c, d), (e, f) = pts
    dx, dy = x-a+c-e, y-b+d-f
    det = (a-c)*(f-d) - (e-c)*(b-d)
    g = (dx*(f-d) - dy*(e-c))/det
    k = ((a-c)*dy - (b-d)*dx)/det
    ax, bx = a*(1+g)-x, e*(1+k)-x
    ay, by = b*(1+g)-y, f*(1+k)-y

    def project(u, v):
        q = 1+g*u+k*v
        return (ax*u+bx*v+x)/q, (ay*u+by*v+y)/q
    return project


def correlation(n, ink, total, square, lit):
    denom = ink*(n-ink)*(n*square-total*total)
    return (n*lit-ink*total)/math.sqrt(denom) if denom > 0 else 0


def compare(photo, corners, rows, native):
    w, h, rgb = photo
    project = projector(w, h, corners)
    scores = []
    for transform in range(len(PANEL)):
        trials = []
        for dx in (-1, 0, 1):
            for dy in (-1, 0, 1):
                full, nonce = [0]*5, [0]*5
                for x0, y, bits, has_nonce, start in rows:
                    v = (y+dy+0.5)/720
                    for j, bit in enumerate(bits):
                        u = (x0+j+dx+0.5)/1280
                        if not (0 <= u <= 1 and 0 <= v <= 1):
                            continue
                        x, z = project(*unit_map(transform, u, v))
                        pos = 3*(int(z)*w+int(x))
                        r, g, b = rgb[pos:pos+3]
                        lum = r+2*g+b
                        for acc in ((full, nonce) if has_nonce and j >= start else (full,)):
                            acc[0] += 1
                            acc[1] += bit
                            acc[2] += lum
                            acc[3] += lum*lum
                            acc[4] += lum*bit
                a, b = correlation(*full), correlation(*nonce)
                trials.append((min(a, b), a, b, dx, dy))
        scores.append(max(trials))
    best, second = sorted(range(len(scores)), key=scores.__getitem__, reverse=True)[:2]
    score, text, nonce, dx, dy = scores[best]
    gap = score-scores[second][0]
    clear = score >= 0.55 and gap >= 0.18
    # Native portrait -> logical guest -> handheld landscape -> D-pad at top.
    # The last view is derived, independent of how the camera was held.
    native_panel = compose(PANEL.index(TRANSFORMS[native]), best)
    portrait = PANEL.index('cw90')
    return dict(result='candidate' if clear else 'inconclusive',
                panel_basis='normalized_handheld_landscape',
                guest_to_panel=PANEL[best] if clear else None,
                native_to_panel=PANEL[native_panel] if clear else None,
                guest_to_portrait_dpad_at_top=PANEL[compose(best, portrait)] if clear else None,
                native_to_portrait_dpad_at_top=PANEL[compose(native_panel, portrait)] if clear else None,
                guest_axis_scales=([720/1280, 1280/720] if best & 4 else [1, 1]) if clear else None,
                score_gap=round(gap, 5),
                scores={k: round(v[0], 5) for k, v in zip(PANEL, scores)},
                best_text=round(text, 5), best_nonce=round(nonce, 5), best_offset=[dx, dy])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('mode', choices=['g01', 'xmessage'])
    parser.add_argument('frame', type=Path)
    parser.add_argument('source', type=Path, help='G01 Ubuntu ELF or Xorg libXfont2.so.2.0.0')
    parser.add_argument('--photo', type=Path)
    parser.add_argument('--corners', type=float, nargs=8,
                        help='LCD edges in handheld landscape TL TR BR BL order, measured in photo x y')
    args = parser.parse_args()
    require(bool(args.photo) == bool(args.corners), 'supply photo and corners together')
    frame = args.frame.read_bytes()
    w, h, rgb = ppm(frame)
    require((w, h) == (720, 1280), 'expected native portrait PPM')
    g01 = args.mode == 'g01'
    require(not g01 or sha(frame) == G01_SHA, 'not the archived G01 frame')
    font = glyphs(args.source.read_bytes(), g01)
    native, rows, metrics = (g01_check if g01 else x_check)(rgb, font)
    report = dict(mode=args.mode, frame_sha256=sha(frame), source_sha256=ELF_SHA if g01 else LIB_SHA,
                  native_to_guest=TRANSFORMS[native], glyphs=metrics, photo=None,
                  physical_panel_confirmed=False, guest_3d_confirmed=False)
    if args.photo:
        data = args.photo.read_bytes()
        require(data != frame, 'frame cannot serve as photo')
        report['photo'] = dict(sha256=sha(data), corners=args.corners,
                               **compare(ppm(data), args.corners, rows, native))
    print(json.dumps(report, indent=2))
    if args.photo and report['photo']['result'] != 'candidate':
        raise SystemExit(2)


if __name__ == '__main__':
    try:
        main()
    except (OSError, ValueError) as error:
        raise SystemExit(str(error))
