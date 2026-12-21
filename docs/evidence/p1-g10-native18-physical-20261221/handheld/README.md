# Handheld shape check for the wide-y hypothesis

Numeric bounds only. No G10 photograph, camera pixels or application frame
are used. The existing G09 handheld program pins its own JPEG, regions
and lower-right notch. The G10 marker checker tests a composed P6, before
physical display. This check covers the gap between them for a square
cursor allocation with a single corner notch.

## Reproduce

Run these commands from this directory.

```sh
sha256sum -c SHA256SUMS
python3 -B -m unittest -v test_compare
python3 -IB compare.py --g09 ../..
python3 -IB compare.py 61 67 61 67 14 18 14 18 -26 -22 -26 -22
```

The last line is **synthetic**. Enter closed lower and upper bounds in
order for outer width, outer height and optionally notch width, notch height,
signed horizontal and vertical displacement of notch center from box center.
Right and down are positive. LT means left/top, RB means right/bottom.
Use D-pad left, plus button upper right, all four active panel corners
identified, no software mirroring. Map measured edge coordinates through
the inverse panel homography to 1280×720 before computing lengths. Raw
camera distances across a tilted panel are unsuitable. Refit across both
panel-edge and feature thresholds. Expand intervals for distortion, fitting,
blur, resampling, rounding and corner uncertainty. Without defensible
total bounds treat the outcome as a sensitivity check only. No confidence
level can be assigned from the G09 threshold sweep. Independent intervals
discard correlations and may admit extra possibilities.

## Model and interpretation

The producer uses normalized top-first coordinates. G09 mapped guest
`(u,v)` to `(1-v,u)`. G10 wide-y maps to `(u,1-v)`. For each of eight
full-frame downstream symmetries D, the script tests the **net** map
`D ∘ wide-y`. The unscaled source model is a full 64×64 square with a
16×16 notch in an unknown corner. Its offset is (±24,±24). Clipping,
changed cursor content, occlusion, unknown aspect fit or loss of the
rectangle can invalidate this shape model.

| Net axes | Outer width × height | Notch width × height | Absolute offsets | Ratio |
|---|---:|---:|---:|---:|
| Preserved | 64 × 64 | 16 × 16 | 24, 24 | 1 |
| Exchanged | 113.78 × 36 | 28.44 × 9 | 42.67, 13.5 | 256/81 |

`ratio_only` ignores absolute size. `outer_models` requires both dimensions
to match. Each candidate in `cases` also fits all supplied notch fields.
Keep every matching case. Empty means outside the declared model/bounds.
Both outer models surviving means insufficient precision. A square alone
allows four net orientations. A matching notch of unknown source corner
also allows four if considered in isolation.

**Conditional cross-check.** Suppose D and the logical corner are unchanged
since G09. The old crossed aspect restricts D to the four non-swapping
symmetries. Relative to the G09 photograph, the new displacement vector
in normalized units is transformed by D ∘ transpose ∘ D⁻¹. Thus in
handheld units `(dx,dy)` becomes either `(16dy/9,9dx/16)` or its negative.
Outer and notch sizes always exchange axes with these positive factors.
The SHA-pinned G09 threshold sweep projects to 61.77–63.40 × 62.27–63.14
and a notch of 15.35–15.93 × 16.00–16.09. Its paired product for aspect
is `(256/81) / old_ratio`, about 0.9916–1.0047. This empirical projection
retains old edge bias and omits new measurement error. Keep it separate
from the ideal geometric dimensions and do not gate a new picture solely
on these historical ranges.

For a compatible G10 square with a well-localized notch, filter cases
by non-null `if_unchanged_from_g09` only when these assumptions hold.
That field gives the required **guest** corner.

| G10 notch | Remaining guest-to-panel possibilities under continuity |
|---|---|
| LT | upright if guest LT, rotate180 if guest RB |
| RB | mirror_left_right if guest RT, mirror_top_bottom if guest LB |
| RT or LB | no unchanged-map, unchanged-corner solution |

A new LT notch would therefore favor upright only with independent reason
to place the original notch at LT. The test never verifies physical orientation.
Use a paired asymmetric guest marker with readable ordered glyphs and
known physical panel orientation for that separate conclusion.
