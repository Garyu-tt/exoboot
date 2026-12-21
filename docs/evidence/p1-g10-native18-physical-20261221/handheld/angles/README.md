# Planning a handheld X11 photograph

Use the main camera, unmirrored, with the D-pad on the left. Photograph
the whole active display, controls and complete window as squarely as
possible. Keep glare away from the border, text, and a recognizable
off-line detail. Preserve the full-resolution original. Aim for at least
1,200 pixels across the active area. A larger area helps if the first
cell is hard to distinguish. Retake if a marker cannot be identified.

## What identifies the direction

Assume a single perspective view of a flat, uncropped rectangle, correct
handheld labels and one of the eight axis permutations and reflections.
P and Q are the independently identifiable start and end of a horizontal
row in **reading order**. F is independently known to be above or below
that row. Raw ink does not necessarily reach the outer grid coordinates.

An identified whole side AB is enough for the ideal direction test. Label
the edges 0 through 3 in TL → TR → BR → BL order. The signs of oriented
areas PQA and PQB identify the forward side of the row relative to AB.

| Signs | Forward edge relative to AB |
|---|---:|
| − + | 0 |
| + − | 2 |
| − − | 1 |
| + + | 3 |

The first two cases cross the finite edge. In the last two the row runs
along or against the source edge. These signs survive an orientation
preserving projective map with positive homogeneous denominator. The sign
of PQF, corrected for the known source side, supplies parity. One endpoint
of AB alone provides only one of the two edge signs. P and Q alone leave
two possible parities. Reversing P and Q can give a wrong, unique result.

For redundancy use **three** labelled consecutive rectangle corners. Both
intact sides must agree. Either the physical panel or a separately identified
axis-aligned window can serve, provided the row lies strictly inside. Reject
an uncertain sign, ambiguous source feature, inconsistent labelling or
unknown mirroring. No hidden vertex is inferred. This method checks direction
only. Requiring all four corners of each rectangle remains appropriate for
the published scale and placement checks.

## Synthetic calculations

The model uses a 520×140 guest rectangle starting at (40,40) and a possible
marker origin at (56,60). The X geometry request cannot establish actual
border extents. The 71-cell text box spans 426×13 guest pixels. Its first
and last top-row centers are 425 pixels apart. F is directly below P by
12 pixels for the first cell's lower-left center, or by 32 for a hypothetical
independently recognizable detail. No such detail is asserted to exist.

For a frontal 900–1,200 pixel display the row spans 299–398 camera pixels
without axis exchange or 168–224 with it. The 12-pixel offset becomes
8.4–11.3 or 15–20 respectively. A second synthetic view includes shear and
a 6% change in the projective denominator. Error limits are ±3 camera pixels
per panel coordinate, ±2 for other marks and ±0.5 in guest layout.

| Width and camera | First tested integer gap separating all eight | Worst baseline angle bound at gap 12 |
|---|---:|---:|
| 900 frontal | 6 | 9.30° |
| 900 oblique | 7 | 10.15° |
| 1200 frontal | 5 | 6.72° |
| 1200 oblique | 5 | 7.31° |

The angle uses independently bounded rectified endpoints relative to
the nearest handheld axis, requiring less than 45°. Parity uses the exact
minimum and maximum of the original camera determinant over the 64 vertices
of the three point-error boxes. This avoids counting shared panel-corner
uncertainty twice. These are deterministic examples. They exclude lens
distortion, glare, marker bias and guessed reading order.

With the 12-pixel gap, the two-edge method identified the direction in
256 of 256 synthetic single-occlusion cases. The published checker retained
ambiguous direction intervals at this gap. At gap 32 it resolved all
directions yet gave zero full geometry candidates at the stated errors.
With both camera error limits reduced to 0.3 pixels, all 32 ideal full
layouts passed the published arithmetic. Real errors need independent
measurement. Never lower declared errors to obtain a pass.

## Reproduce

Run here using Python 3.10+ and the unchanged local Exoboot tree. The script
pins the original handheld metrics module, which checks its own dependencies.
All inputs are synthetic numbers. No photo, capture, device or live data
is used. No session, pixel match, physical candidate or camera pairing follows.

~~~sh
sha256sum -c SHA256SUMS
python3 -IB angles.py | cmp - report.json
python3 -B -m unittest -q test_angles
python3 -OB -m unittest -q test_angles
~~~
