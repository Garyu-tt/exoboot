#!/usr/bin/env python3
"""Correlate one private owner photo with boot timestamps. No file writes."""
from pathlib import Path
import argparse
import hashlib
import json
import numpy as np
from scipy.ndimage import gaussian_filter, map_coordinates


def sealed(path, sha):
    raw = path.read_bytes()
    if hashlib.sha256(raw).hexdigest() != sha:
        raise ValueError('input SHA mismatch for ' + path.name)
    return raw


def rows(raw):
    return [x for x in raw.split(b'P1GPU-DMESG-END')[0].splitlines()
            if x.startswith(b'[') and x[16:17] != b' '][-26:]


def corr(v, w):
    a, b = v - v.mean(), w - w.mean()
    scale = np.linalg.norm(a) * np.linalg.norm(b)
    if not scale:
        raise ValueError('missing contrast')
    return round(float(np.sum(a*b)/scale), 5)


def audit(photo, raster, g03, g02, elf):
    jpeg = '692f4a4bc4e99af6f8f9d909781e1997eba1ba249c0d5169b16fc8415e4dcea4'
    sealed(photo, jpeg)
    raw = sealed(raster, 'c782b90048d2f625c8545a5dcb37cede8e7249dcc32dc7494e8b2533ba3faca6')
    green = np.frombuffer(raw, np.uint8).reshape((2560, 1440, 3))[:, :, 1].astype(float)
    signal = green - gaussian_filter(green, (5, 4))
    font = sealed(elf, 'f883f62f6ac4bc06f4e295f74f16fccf10eece84c249aee772b4297a70ddf390')
    bits = np.frombuffer(font[0x18afee0:0x18b0ee0], np.uint8).reshape(256, 16, 1)
    glyphs = np.unpackbits(bits, axis=2).astype(float)
    new = rows(sealed(g03, 'a1525d6916f42f3a6e8fde3e2b233623625dee78eb33f4faafaecef4ba3121b2'))
    old = rows(sealed(g02, '7a764ae00e4d471bcfcf95d5e30ea41df3304d454c8a3a427379b66a006a733d'))
    # Local fit from the message bodies, excluding all 14 timestamp columns.
    y, x = np.indices((26*16, 90*8)) + .5
    sx = 353.897475 + .657800486*x + .0163284234*y - .0000169706827*x*y
    sy = 2083.08936 + .00105655455*x - 2.08340289*y + .0000297431256*y*y
    observed = map_coordinates(signal, [sy, sx], order=1)

    def estimate(lines):
        cells = [glyphs[np.frombuffer(l.ljust(90, b' '), np.uint8)] for l in lines]
        expected = np.array(cells).transpose(0, 2, 1, 3).reshape(y.shape)
        smooth = gaussian_filter(expected, (.48, 1.08))
        return smooth - gaussian_filter(smooth, (2.3, 6))

    def fractions(t):
        # Six fractional digits only. Excludes brackets and repeated integer seconds.
        return t[:, 56:104].reshape(26, 16, 48)

    controls = {}
    for run, lines in [('G03', new), ('G02', old)]:
        pred = estimate(lines)
        actual, expected = fractions(observed), fractions(pred)
        controls[run] = {
            'first': lines[0].decode('ascii'), 'last': lines[-1].decode('ascii'),
            'full_correlation': corr(pred, observed),
            'fractional_digits_correlation': corr(actual, expected),
            'fractional_digits_by_row': [corr(l, r) for l, r in zip(actual, expected)],
        }
    comparisons = zip(*(controls[name]['fractional_digits_by_row'] for name in ('G03', 'G02')))
    return dict(photo_sha256=jpeg, controls=controls,
                g03_higher_rows=sum(u > v for u, v in comparisons),
                same_frame_capture_verified=False, xorg_confirmed=False, guest_3d_confirmed=False)


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    for key in ('photo', 'raster', 'g03', 'g02', 'elf'):
        p.add_argument(key, type=Path)
    print(json.dumps(audit(**vars(p.parse_args())), indent=2))
