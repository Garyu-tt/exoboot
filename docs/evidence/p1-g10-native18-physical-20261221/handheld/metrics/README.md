# G10 handheld geometry from numerical landmarks

The tool reads coordinates and optionally an independently verified G10
geometry report. It never opens a photograph, P6, guest log or device.
It reuses SHA-pinned G03 `panel_geometry.py` for convexity, forward
projection, eight symmetries and composition, and G10
`coordinates/readback_geometry.py` for bounded input, strict JSON and
the sealed marker definitions. The original guest is 1280×720. Its
720×1280 wide-y producer reflects normalized Y before downstream display.

## Input

Label the physical panel in handheld order, D-pad on the left, with
camera mirroring excluded. Account for the actual decoded orientation.
Use one full uncropped active area, an identifiable complete window,
a directed line and a distinct off-line feature. If the markers are
missing, obscured or not independently recognizable, stop at inconclusive.
The public marker definition establishes no exact outer window size.

This is a **synthetic identity** example using ideal zero errors. Measure
actual errors separately. Substitute only independently obtained numbers.

```json
{
  "photo_size":[1280,720],
  "panel":[[0,0],[1280,0],[1280,720],[0,720]],
  "window":[[52,64],[588,64],[588,270],[52,270]],
  "guest_window":[52,64,588,270],
  "text_origin":[80,106],
  "line":[[80.5,106.5],[505.5,106.5]],
  "guest_feature":[64,78],
  "feature":[64,78],
  "panel_error":0,"feature_error":0,"layout_error":0
}
```

* Camera units are edge-based pixels with x right and y down.
  Supply panel and window corners in physical TL, TR, BR, BL order,
  independent of how their contents are rotated.
* `guest_window` is the corresponding left, top, right, bottom rectangle
  in **guest edge coordinates**, including the same border on both sides
  of the comparison. A producer point (a,b) converts to guest coordinates
  (16a/9, (1280−b)9/16). This continuous inverse cannot reconstruct lost
  detail. Do not infer guest layout by fitting the camera measurements.
* `text_origin` is the original guest cell-grid origin. The two photo
  `line` points must correspond to the first and last **top-row pixel
  centers** of the whole 71-cell 6×13 box, ordered by reading direction.
  They lie at (x+0.5,y+0.5) and (x+425.5,y+0.5). The visible white ink
  need not touch them. Include grid-fit and sampling errors. `guest_feature`
  and `feature` identify one matching, asymmetric upper-left window
  landmark off that axis. Use the first cell's lower-left pixel center
  (x+0.5,y+12.5) only if the corresponding grid corner is identifiable
  independently of the hypothesized upright direction.
* `panel_error` and `feature_error` bound each camera coordinate of the
  panel corners and all other camera points respectively. `layout_error`
  bounds each guest window and feature coordinate in guest pixels.
  Include uncertainty from lens distortion, threshold choices, perspective
  fits and producer sampling. These are deterministic bounds. There is
  no statistical confidence level or automatic lens correction.
* For the reviewed route add `frame_sha256` to the measurements, equal
  to the frame digest in the independently trusted exact stdout of
  `readback_geometry.py`. Supply that **report's** separate digest to
  the CLI. The checker validates its view and three original marker
  anchors. It does not rerun pixel or receipt verification. A copied
  digest cannot prove that the camera exposure captured the same frame.

## Run

```sh
sha256sum -c SHA256SUMS
python3 -B -m unittest -v test_metrics
python3 -OB -m unittest -q test_metrics
python3 -IB metrics.py "$POINTS" --geometry "$REPORT" --geometry-sha256 "$REPORT_SHA"
```

With coordinates alone omit both optional arguments and the frame field.
This planning mode exits 3 even for a perfect fit. With a reviewed report,
exit 0 indicates an upright geometric candidate. Exit 4 identifies a
different compatible orientation, 3 an inconclusive result or mismatch,
and 2 invalid inputs. No exit proves camera pairing, physical orientation,
application identity or acceleration.

## Bounds and interpretation

The inverse projection uses signed triangle areas. For panel vertices
A,B,C,D and a point P, the odds u/(1−u) are
DA(P)·BCD·ABC / (BC(P)·DAB·CDA). The v odds are
AB(P)·CDA·BCD / (CD(P)·ABC·DAB). Each area gets a first-order bound plus
all pairwise error products, evaluated in rational arithmetic. The tool
rejects uncertain signs. Reusing the bounds independently can widen them.

Only a unique separated line and feature direction can select an
orientation. The window sides must agree after inverse projection.
Both scale intervals and their quotient must lie wholly inside the
declared engineering band [0.95,1.05] and all positions must be compatible.
An aspect interval wholly outside the band gives `aspect_mismatch`.
`layout_mismatch` covers conflicting locations or sizes. Wide intervals
can remain inconclusive. A normalized swap can fit a rotated model yet
give physical guest x/y pixel lengths in the ratio 81/256. Such a result
never counts as upright.

Seven synthetic test groups cover all eight transforms, projection
uncertainty, both band edges, incorrect order, translation, anisotropic
scaling, ambiguous points, altered geometry and stale digests. No actual
G10 photograph or physical measurement is included.
