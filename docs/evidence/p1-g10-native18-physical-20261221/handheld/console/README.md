# G10 console text on the physical Switch Lite

**Upright, readable and compatible with the expected cell proportions.**
The owner supplied a new full handheld photograph at 03:29:12 local time
on December 21. The D-pad is on the left. The first timestamp column
runs down the left edge. The guest messages read left to right with
increasing timestamps from top to bottom. In particular the 1280×720
virtual view now appears in landscape with the intended top edge.

The original 160×45 text console predicts **8×16** per character on the
1280×720 handheld plane. The [measurement](measurement.json) for the
27 visible lines gives **7.909×16.042**. The resulting normalized ratio
is **0.986**, within the [chosen 5% band](../metrics/README.md).
The earlier [G09 observed ratio](../../../p1-g09-native17-physical-20261220/handheld/README.md)
was 3.165 for a region believed to be square. That magnitude of axis
distortion is absent here. Keep the [G10 view and native output](../../G10-DRIVER-0112.md).
No change was made to the Ubuntu desktop orientation.

## Matching the session

The guest clock matches the panel across multiple nonuniform rows.
The second mapping check ends at 205.451738. Driver initialization
is at 215.345008. The console reports 160×45 at 217.354513, fb0 at
219.023207 and a read-only mount of vda at 288.904711. The final row
has 123 ASCII characters. The two rows above it have 70 and 88.
The guest terminal and the kernel console carry different content.
We used only the original kernel lines, excluding the later dmesg copy.
The [script](console_pitch.py) can recompute all 27 lengths from the
exact private serial prefix. It emits no serial text or image.

At 01:27:11 UTC the sealed pre-help snapshot confirmed the module
fixture, device rows, connected Virtual-1 at 1280×720 and read-only
ext4 mount. At the end of its separate runner prefix, producer and
consumer were 350, with 348 resource frames, two clears and zero
readbacks. This establishes the stage of the visible content. The
photo is not assigned to a specific producer number.

| Private record | SHA-256 |
| --- | --- |
| Snapshot | `9c51eef9e574191f89ef9338990a8264fccf677ea568a22193169002225a289a` |
| Requests | `c45089daeba6daba980f4bd13a5b57eaa841d132b18d78f3ede6a37e1789d5f2` |
| Serial, 58,485 bytes | `98536a0950ae96d7f4113a0bee3ad462e8ebbda46fc81a5587e35d4a43e2f688` |
| Runner, 1,707,305 bytes | `5613c26cd17360ce9c4676606918b8a3a333c843411bd101722067bb8dd718cf` |
| Started configuration | `b66442c274ce2b17b0f93ac9d02fa401e6db8e60552e472b6de75b7c4ee2d05d` |

## Measurement

1. Measure the green-channel transitions between the active display and
   the black bezel, rejecting ambiguous crossings. Fit four lines with
   residual filtering. Project the positions of bright samples into a
   1280×720 rectangle using the intersections. The two physical axes
   are defined by the control layout. There is no image editing.
2. Locate rows from gaps between dense bands of timestamp ink. The
   pitch and number of rows are free at detection time. Require exactly
   27 bands. Regress the median row positions against their indices.
3. For each band identify the rightmost dense text region, filtering
   isolated scratches and reflections. Fit the last ink position against
   the independently known column count, allowing an intercept for the
   left edge and final glyph bearing. The correlation is 0.999977 in
   timestamp order and −0.154777 in reverse order. No row was omitted.
4. Compare the two measured pitches divided by 8 and 16 respectively.
   The baseline uses the midpoint of the panel transition and a green
   threshold of 180. Across 25 combinations, column pitch was
   7.900–7.928, row pitch 16.017–16.071 and their normalized ratio
   0.9859–0.9873. All results fell in the same engineering band.

These are threshold sensitivity ranges. They do not model lens distortion
or provide a confidence interval. The residual 1.4% difference is too
small to justify retuning the display from this photo. The measurement
covers kernel text only. It cannot certify the Xorg window, X cursor,
composed readback, KDE session or guest application renderer.

## Reproduce

Run from this directory with Python 3, NumPy and FFmpeg. Both Python
modes passed the five numerical controls. They exercise perspective,
correct spacing, reversed or missing lines, axis distortion, reflection
and a wrong-session rejection. The last command requires the owner's
private JPEG and the archived serial prefix. Omit the serial option for
a photo-only replay against the pinned line lengths.

```sh
sha256sum -c SHA256SUMS
python3 -B -m unittest -q test_console_pitch
python3 -OB -m unittest -q test_console_pitch
python3 -B console_pitch.py "$JPEG" --serial "$SERIAL"
```

The measured result is pinned to the original JPEG and exact BGR24 decoder
output. A different decoder may fail this check. Only measurements,
hashes and source code are published.
