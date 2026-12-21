#!/usr/bin/env python3
"""Numeric shape compatibility, top first, after full-panel rectification."""
import argparse
import hashlib
import json
import math
from pathlib import Path

NAMES = ('upright', 'mirror_left_right', 'mirror_top_bottom', 'rotate180',
         'transpose', 'cw90', 'ccw90', 'anti_transpose')
W, H = 1280, 720
OLD = 'f3774d65e1bae6bf37b30eaddc2709eb1fb1b3c6fec00039e088437c1b565162'


def effective(downstream):
    """Apply the vertical reflection before a normalized downstream symmetry."""
    return downstream ^ (1 if downstream & 4 else 2)


def shape(code, corner):
    """Guest square and notch on the normalized handheld rectangle."""
    x, y = (-1 if corner[0] == 'L' else 1), (-1 if corner[1] == 'T' else 1)
    if code & 4:
        x, y = y, x
    a, b = (W/H, H/W) if code & 4 else (1, 1)
    return (64*a, 64*b, 16*a, 16*b,
            (-24 if code & 1 else 24)*x*a, (-24 if code & 2 else 24)*y*b)


def compare(bounds):
    # Closed, caller-supplied worst-case intervals. No probability assumptions.
    if len(bounds) not in (2, 6):
        raise ValueError('supply outer width,height and optionally notch width,height,dx,dy')
    for i, pair in enumerate(bounds):
        if len(pair) != 2 or any(type(x) not in (float, int) or not math.isfinite(x)
                                 or abs(x) > (W, H)[i % 2] for x in pair):
            raise ValueError('bad interval')
        if pair[0] > pair[1] or (i < 4 and pair[0] <= 0):
            raise ValueError('bad extent')
    (wl, wh), (hl, hh) = bounds[:2]
    def fits(code, corner, n):
        return all(lo <= target <= hi for (lo, hi), target in
                   zip(bounds[:n], shape(code, corner)))
    if not math.isfinite(wh/hl):
        raise ValueError('bad ratio')
    size = [k for k in (0, 4) if fits(k, 'LT', 2)]
    out = {'outer_models': ['square' if not k else 'crossed' for k in size],
           'ratio_only': [name for name, value in [('square', 1), ('crossed', 256/81)]
                          if wl/hh <= value <= wh/hl],
           'outer_ratio_bounds': [wl/hh, wh/hl],
           'notch_observed': len(bounds) == 6, 'physical_orientation_verified': False}
    # Old G09 is crossed, with a bottom-right notch. If the downstream map
    # and logical cursor stayed the same, they impose an additional condition.
    cases = []
    for d in range(8):
        k = effective(d)
        corners = [c for c in ('LT','RT','LB','RB') if fits(k, c, 6)]
        if not corners:
            continue
        # The old clockwise turn moves LT to RT. An unswapped downstream
        # can then flip either axis. Invert that route for the observed RB.
        # Inverse of clockwise R(u,v)=(1-v,u) is (v,1-u).
        old_corner = ('L' if d & 2 else 'R') + ('B' if d & 1 else 'T')
        cases.append(dict(downstream=NAMES[d], guest_to_panel=NAMES[k],
                          possible_guest_notches=corners,
                          if_unchanged_from_g09=old_corner if d < 4 and old_corner in corners else None))
    out['cases'] = cases
    return out


def projection(evidence):
    raw = (evidence / 'p1-g09-native17-physical-20261220/handheld/measurement.json').read_bytes()
    if hashlib.sha256(raw).hexdigest() != OLD:
        raise ValueError('G09 reference changed')
    ref = json.loads(raw)
    r = ref['ranges']
    # Under a constant D the two photos differ by transpose or anti-transpose.
    def span(name, factor):
        return [v*factor for v in r[name]]
    outer = [span('height', W/H), span('width', H/W)]
    notch = [span('notch_height', W/H), span('notch_width', H/W)]
    delta = [[(lo-b)/2, (hi-a)/2] for (lo, hi), (a, b) in zip(outer, notch)]
    return dict(g09_width_height_projected=outer, g09_notch_projected=notch,
                g09_absolute_offsets_projected=delta,
                g09_ratio_projected=[(W/H)**2/q for q in reversed(r['ratio'])],
                threshold_trials=ref['threshold_trials'], confidence_level=None,
                assumed_same_map_and_cursor=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--g09', type=Path, help='public Exoboot docs/evidence directory')
    parser.add_argument('limits', type=float, nargs='*', help='lo hi pairs for W H [w h dx dy]')
    args = parser.parse_args()
    if args.g09 and args.limits:
        parser.error('keep projections separate from observation bounds')
    try:
        result = projection(args.g09) if args.g09 else compare(
            [args.limits[i:i+2] for i in range(0, len(args.limits), 2)])
    except (ValueError, OSError, OverflowError) as e:
        parser.error(str(e))
    print(json.dumps(result, indent=2, allow_nan=False))
