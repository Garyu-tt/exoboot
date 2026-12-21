# G06 marker coordinate audit

Seven CPU-only tests passed with the original font and archived G01
negative control. The tests exercise the source transforms without a GPU
or panel. Whether the G06 marker appeared on the Switch remains open.

## What the sources imply

The G06 `xorg.sh` lines 241–242 request a 520 × 140 xmessage window at
(40,40). The sealed G06 analyzer and original libXfont2 fixed font specify
71 cells of 6 × 13 pixels. The resulting 426 × 13 glyph box has 972 ink
positions including 531 for the last 32 characters. Actual text origin,
window borders, clipping and font selection need the captured content.

The following formulas assume one 1280 × 720 visible crop. Coordinates
(x,y) denote integer indices from its top left. Let (a,b) be the crop
origin in a texture of size W × H.

1. Skrillex `tools/virgl/virtio_gpu_virgl.c` lines 45–94 forward the actual
   renderer resource, dimensions, flags, crop and damage. In
   `source/virtio_gpu.c` lines 472–478 a 2D resource gets flags 1, while
   3D supplies its own flags. Use the import selected for the specific G06
   capture. An earlier fbcon texture cannot substitute for that record.
2. Exoboot `tools/p1/native-virgl-presenter.c` lines 245–248 and 269–287
   use nearest sampling. For pixel centers, s=(a+x+0.5)/W and
   v=(b+y+0.5)/H. Texture t is 1−v when Y_0_TOP is set and v otherwise.
   The sampled row is H−1−b−y or b+y respectively. This addresses storage
   orientation before any panel rotation. Caller lines 301–312 use the
   crop size for logical geometry and place it at logical (0,0).
3. `native-presenter-geometry.c` lines 6–48 apply clockwise 90° with scale
   1 and zero margins for this crop. GL bottom-origin indices are
   (719−y,1279−x). The capture reverses GL rows at lines 94–107 of the
   presenter. Thus the native top-origin P6 indices are **(719−y,x)**.
   The requested window footprint occupies columns 540–679 and rows
   40–559 before borders. The analyzer names the **inverse** P6 → guest
   transform `ccw90`. Its forward guest → P6 transform is `cw90`.
4. Readback comes before swap at lines 342–353. The stream counters follow.
   `native-output-device.c` lines 19–40 request current mode and 720 × 1280,
   then check the demo surface state. The check does not attest the physical
   output plane's source/destination rectangles, transform or panel mounting.

## Distinguishing a rotation from a reflection

Use the ordered top-left, top-right and bottom-left glyph-box corners,
or two signed directions along the text and down the glyphs. In a common
top-origin basis their signed area stays positive under rotation and changes
sign under reflection. A line direction alone is insufficient. Supply the LCD
corners in handheld landscape order, D-pad on the left. Exclude mirrored
camera acquisition. Do not equate the camera's image orientation with this basis.

| Mapping | D-pad at top, normalized portrait | D-pad at left, normalized landscape |
|---|---|---|
| Nominal guest output with no later transform | (1−v,u) | (u,v) |
| Earlier G03 photo, guest to panel | (u,1−v) | (1−v,1−u) |
| Native P6 to panel **if** G03 repeats with the nominal P6 | (v,u) | (u,1−v) |

For the G03-like case, guest horizontal and vertical pixel spacings in
physical pixels would scale by 720/1280 and 1280/720. The earlier G03 photo
has no paired capture. Its result cannot identify a G06 transform.

First compare the G06 import, crop and independent marker mask to the same
composed P6. If the P6 mapping is already wrong, inspect texture storage,
Y_0_TOP and source crop before composition. A single inverted logical Y axis
would yield the P6 transpose (y,x). If the P6 passes and a well-attributed
photo repeats G03, prioritize the path after composition from EGLStream
consumer to the active output plane. A normalized transpose there would explain
the observation. Rotation alone cannot change handedness. The failing component
remains undetermined.

## Reproduce

From this directory, set absolute paths to the Skrillex checkout,
the original Ubuntu libXfont2 and a fresh destination for the analyzer.
See the [parent instructions](../README.md) for the required sources.

~~~sh
export SKRILLEX_ROOT P1_XFONT G01_SAMPLE
python3 -IB ../prepare_panel.py "$FRESH_ANALYZER"
export G06_ANALYZER="$FRESH_ANALYZER/panel_geometry.py"
sh check.sh
~~~

The optional G01_SAMPLE check reads the original G01 capture, confirms its
compatible geometry and rejects it in the G06 glyph search. The harness pins the original
presenter and geometry source hashes and extracts the real option parsing,
rectangle and draw functions verbatim. It compiles those with the original
geometry unit and Skrillex texture types. Local stubs record vertex attributes.
The test uses mathematical triangle interpolation, texel selection and GL
row conventions. It does not execute a shader, import EGLImages or test driver
precision. Each of four configurations checks all 921,600 pixel centers, the
inverse pointer mapping and the reviewed G06 Python analyzer's byte offsets.
The two source rectangles are a whole 1280 × 720 texture and a 1280 × 720
crop at (57,38) in 1399 × 811. Both source Y flags are exercised. The test
uses numeric coordinates and font bits. The historical negative control reads
an existing capture. The harness creates no raster or photograph.

After independent G06 collector validation, an optional read-only check joins
the selected import from `receipt.json` with the publication check, full P6 digest, metadata and
the exact sealed glyph matcher. Use original local files.

~~~sh
python3 -B marker_source.py "$RECEIPT" "$PPM" "$P1_XFONT"
~~~

The collector permits any in-bounds positive crop. This fixed-size marker
analysis requires exactly 1280 × 720 visible pixels. A padded texture and a
nonzero crop origin remain possible. Exit status 0 denotes the expected
composition, 2 denotes incompatible evidence or no unique marker, and 3
denotes a detected marker with a different orientation. This supplementary
check does not verify physical provenance, client authentication, a visible
frame, desktop readiness or guest hardware acceleration.
