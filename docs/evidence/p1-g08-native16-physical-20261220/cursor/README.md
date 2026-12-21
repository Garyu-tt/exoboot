# G08 cursor aspect prediction

At the [cursor observation](../G08-READY-1752.md), frame 1565 had
a 1280 by 720 resource 2 (texture 1) and a 64 by 64 cursor resource 5
(texture 3), both with flags 1. The subsequent Xorg scanout used resource 4 with
flags 0 alongside cursor 5 with flags 1. The test varies these flags
independently, including both observed pairs. The model assumes the full
scanout crop. The actual crop, hotspot, visible ink, source pixels and
physical shape remain unmeasured here.

## Code path

* Skrillex `source/virtio_gpu.c` lines 775–795 reads the pointer and hotspot
  and requires a 64 by 64 cursor. `tools/virgl/virtio_gpu_virgl.c` lines
  47–76 and 98–121 check texture metadata, retain the hotspot across moves
  and forward the scanout crop and cursor. There is no cursor rescaling.
* Exoboot `tools/p1/native-virgl-presenter.c` lines 230–248, 269–287 and
  301–331 use nearest sampling and one geometry for both quads. Flags 1
  invert the texture T coordinate. The hotspot translates the cursor.
  The scissor clips outside the scanout. None changes the axis scales.
* `native-presenter-geometry.c` lines 6–25 rotate clockwise 90° for the
  requested mode. Scale is min(720/720,1280/1280) = 1. Offsets are zero.
  A guest pixel (x,y) lands at top-first native (719−y,x). The full
  cursor texture at guest top-left (a,b) spans [720−b−64,720−b) by
  [a,a+64) in the native buffer. A smaller crop can change the uniform
  scale. The visible X may occupy only a fraction of the texture.
* `native-output-device.c` lines 19–37 check requested current mode and
  demo dimensions. This cannot establish display-plane geometry.
  `native-virgl-presenter.c` lines 293–295 restrict optional capture to
  scanout or flush. A later P6 needs independent evidence of the same
  stable cursor and scene. It cannot retroactively capture frame 1565.

## Predicted extents

Use physical LCD coordinates with the D-pad on the left. Let w,h be the
visible guest ink spans. After rotation the native P6 spans h,w. If the
output restores landscape by a quarter turn, the spans become w,h.
If the native axes instead fill the landscape dimensions directly, the
spans become (16/9)h,(9/16)w. The latter includes the normalized G03
anti-transpose hypothesis. Signs of the axes do not change these extents.

| Square outline of side d | Width | Height | W/H | Diagonal to horizontal |
|---|---:|---:|---:|---:|
| Before swap or aspect preserved | d | d | 1 | 45° |
| G03-like, D-pad left | 16d/9 | 9d/16 | 256/81 | 17.558° |
| Same panel, D-pad at top | 9d/16 | 16d/9 | 81/256 | 72.442° |

These are ideal full-frame predictions. Measure actual ink, never assume
64 opaque pixels. A centered symmetric X cannot identify rotation direction
or reflection. An asymmetric marker and independent camera orientation are
still required. A stretched X alone cannot distinguish a wide source mask
from output scaling or camera perspective. No corrective angle follows.

## Reproduce

Run on Linux with Python 3 and a C11 compiler from this directory.

```sh
sha256sum -c SHA256SUMS
nice -n 19 taskset -c 0 python3 -IB check.py --exoboot "$EXO" --skrillex "$SKR"
```

The test reuses the pinned G08 coordinates harness and panel model. It
extracts the actual shared drawing branch and records numeric vertices with
local C stubs. It checks 65,536 cursor centers including edge clipping,
all four storage origin pairs and unequal hotspot offsets. It also checks all eight
normalized mappings using square and asymmetric outlines in perspective.
No EGL calls, hardware, captured frames or photographs are involved.

For a future calibrated measurement append `--corners` followed by eight
camera coordinates x,y of the active LCD edges in handheld TL TR BR BL
order. Append `--tips` with eight numbers for four measured X extremities
in the same unaltered coordinate system. For a portrait view with D-pad
at the top, handheld TL is camera TR. Use equivalent points in the P6.
The helper rectifies the four points before taking spans. Repeat at the
limits of the edge uncertainty. Blurred or clipped strokes and uncertain
pairing leave the result inconclusive.
