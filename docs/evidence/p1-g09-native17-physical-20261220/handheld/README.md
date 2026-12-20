# G09 handheld measurement, 21 December 2026 at 01:18 local time

The new photograph shows the Switch Lite in handheld landscape with
the D-pad on the left. The active area contains a stippled background
and a small dark region with a missing lower-right corner. There is no
readable xmessage marker. The owner's picture and its decoded pixels
remain private. [Only numeric measurements](measurement.json) are retained here.

The filename time corresponds to 23:18:27 UTC on December 20 if the
camera used the local time zone. The local file modification time was
23:18:29 UTC. The [verified client boundary](../G09-CLIENT-2314.md) at
23:14:53 UTC and the 23:21:00.845605 UTC snapshot both reported producer
1688. The second snapshot has SHA-256
`5b22a3178146b134029fd1f0ac4aae9b22c3476d763aaff63da1efaba554b050`.
Both serial prefixes have the same digest and the later runner extends
the earlier one. This brackets the file time. It does not pair a captured
frame to a camera exposure or prove when the photograph was taken.

## Geometric check

The [reader](measure.py) checks the private JPEG and decoded BGR24 digests.
It uses raw pixel order with FFmpeg 9.0.2, no automatic rotation and no
change of size. Run `python3 -IB measure.py "$LOCAL_JPEG"` with FFmpeg
on PATH. The FFMPEG variable can name the binary. The script reads pixels
without writing any image. It fits the illuminated panel edges with
separate lines, intersects them in handheld order and inverts the
quadrilateral mapping. The units below are distances on the normalized
1280×720 plane. Local green-channel transitions locate the edges.
The source regions were chosen by inspection. Twenty-five combinations
of thresholds check sensitivity, with no camera-lens calibration.

| Quantity | Central estimate | Threshold range |
| --- | ---: | ---: |
| Full width | 111.45 | 110.69–112.24 |
| Full height | 35.21 | 34.75–35.67 |
| Width / height | 3.165 | 3.146–3.187 |
| Notch width | 28.52 | 28.44–28.60 |
| Notch height | 8.78 | 8.64–8.96 |

If the 720×1280 axes fill the handheld rectangle in normalized order,
a square has apparent aspect ratio 256/81 or 3.16049. Undoing this
distortion gives a 62.60×62.69 outer region and a 15.62×16.04 notch.
The measured notch center lies 41.47 units right and 13.21 down from
the outer center. **If** a 16×16 active area occupies the logical
upper-left of a 64×64 cursor, then after the 90° presenter the two
[virtual view hypotheses](../../p1-hoag-display-20261221/virtual/README.md)
predict offsets of (+42.67, −13.50) and (+42.67, +13.50). The latter
agrees more closely, by distances of 1.23 versus 26.74. The logical
location of the active pixels has not been measured. No mirror choice
can be established from the ratio alone.

## Independent opacity issue

G09 imported [cursor 5 at 64×64](../../p1-hoag-display-20261221/g09-mode.json).
The READY runner line at byte 4,833,717 has SHA-256
`66c9167c73fa93f2fa3981f75c3706bc3d88386ffd41f2613da70b8ce843a70d`
including LF. It reports texture 3, format 2, flags 1. The build's
virgl_hw.h with SHA-256
`191ca5cea527949a29e9753b1e31d550f2fed922895d78dabc5c5c3585aa2ff7`
declares 2 as B8G8R8X8_UNORM and 1 as B8G8R8A8_UNORM. The
[presenter](../../../../tools/p1/native-virgl-presenter.c#L201-L210)
sets opaque on the former. The draw call selects that flag even for
a cursor and the shader forces alpha 1. This explains how the full
cursor allocation could obscure the background. The actual texture
contents, padding, hotspot and any recoverable alpha values remain
unmeasured. Orientation and cursor transparency require separate checks.
