# G12 composed frame 1647, numeric pixel check

There is **no bright text in the dark blue box** of this capture. In its entire 293 × 251 raster footprint, no red, green or blue channel exceeds that of the background #102040. The central 277 × 186 rectangle is a single exact RGB value. Some darker detail occurs elsewhere within the box. One image cannot establish whether a text drawing operation followed, failed, used other colors or was obscured. It cannot identify the application by its text.

The read-only checker consumes only frame.ppm and frame.json in a supplied directory. The pinned metadata describes the composed back buffer, frame 1647 after request frame 1646, confirmed producer and consumer 1647, one full 1280 × 720 resource crop, a vertical flip and rotation zero. The file is a top-first 720 × 1280 P6. This is separate from direct panel observation and application timing.

## Observations

All rectangles below use [left,right) × [top,bottom) edge coordinates. JSON arrays list left, top, right, bottom.

* Exactly 73,543 of the 921,600 pixels have unequal channels. Every one lies inside [23,316) × [957,1208). Every pixel inside has R < G < B. The checker first finds the enclosing bounds, then counts **all** enclosed pixels including neutral and white ones. It does not mask possible text.
* The 53 distinct colors inside span channel extrema (0,1,2) through (16,32,64). Exactly 68,732 pixels equal #102040. The largest rectangle of constant #102040 covers [35,312) × [1011,1197), or 51,522 pixels. No threshold choice is necessary to establish the channel maxima.
* In the full image, 137,861 pixels reach at least 128 on every channel. All four pure-white pixels are outside the box on row 664 between x=352 and x=360 inclusive. The rest of the screen is largely a repeating gray pattern. Comparing all rows to the same horizontal positions in rows 64–127 at equal phase modulo 64, deviations above one level cluster on the top and bottom rows, around the box and in a central 36 × 114 patch. The latter is consistent in scale with a projected cursor. This descriptive comparison does not classify symbols or prove a texture identity.

## Geometry

The wide-y edge transform documented in the G12 coordinates README inverts to x × 16/9 and (1280 − y) × 9/16. The outer chromatic support projects to [40.888889,561.777778) × [40.5,181.6875). Filter footprints can cross integer source edges.

For an additional conditional fit, assume an integer-aligned blue fill with black neighboring source texels, full-texture linear filtering in RGB8 and no occlusion of its perimeter. The script enumerates integer edges whose positive-weight support matches the observed box. For each of the four candidates it compares all 1,084 perimeter samples. The 520 × 140 source fill [41,561) × [41,181) has maximum channel error one. The other candidates give 25, 46 and 46. This result is conditional on the model. The directly counted pixel ranges use no such assumptions.

## Reproduce

Use Python 3 and the standard library. The seven synthetic tests require no capture. They include a white pixel within the blue bounds, a one-level difference, a separate interpolation example and all 512 patterns on a 3 × 3 grid.

~~~sh
python3 -IB test_verify.py
python3 -IBO test_verify.py
python3 -IB verify.py "$COLLECTED" | cmp - result.json
~~~

Compare text with LF endings. The numeric result contains both input digests. The files are never rewritten, cropped or resampled.
