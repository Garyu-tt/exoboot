# G08 stock glyph and orientation checks

The G02 xmessage command requests a 520 by 140 window at (40,40).
The G08 string spans 71 fixed-font cells or 426 by 13 pixels.
The stock mask has 980 ink positions, including 539 in its 32-character
nonce. The SHA-256 of thirteen concatenated rows of zero and one bytes
is `a8602b317dd3a71a45a7784f623bd7f6078cd075dc995cdbf1e288d2b00fa24a`.
This is a font property. No captured frame or actual origin is implied.

## Reproduce the local checks

Use prepare_panel.py and coordinates/ beside exercise_g08_reader.py
and its fixtures. The test driver freezes a temporary reader with
synthetic runtime and launcher hashes. The public reader template
deliberately rejects direct imports until it has been sealed.
Run from their parent directory on Linux. Use absolute paths to the
Skrillex sources, the original Ubuntu libXfont2 and a new private analyzer
directory. The G03 analyzer and its tests are checked before substitution.
The analyzer changes only the nonce and the test changes only the expected
ink count.

```sh
unset P1_ROOT G01_SAMPLE
export SKRILLEX_ROOT P1_XFONT
python3 -IB prepare_panel.py "$FRESH_ANALYZER"
export G08_ANALYZER="$FRESH_ANALYZER/panel_geometry.py"
sh coordinates/check.sh
(cd "$FRESH_ANALYZER" && python3 -B -m unittest -v test_panel_geometry)
python3 -B exercise_g08_reader.py --with-coordinates
```

The input and output pins are SHA-256 digests.

| File | Digest |
|---|---|
| Stock libXfont2 | `34df45302c6f25030ef0f0b523e3a76e60a14d75fab78c09b535d46212c24ef7` |
| G08 panel_geometry.py | `823a6f8d57ee1ed43e0462a889f95edecd76b88f01e510fd8241866ca6233a1e` |
| G08 test_panel_geometry.py | `2029473bd882098e5e26bec47206dcc5920a919edd2794284310450ce046df32` |
| G08 clients.txt, 576 bytes | `ff86f48a3396d15b21f505cb95e0ed4de2d56e0622539573080c95a97e4f3bd0` |
| G08 xorg.sh, 15478 bytes | `08e039c4642870a91e460da83a74aa4a9167ca4c0e6895e3b3002db7ef3db224` |

The CPU harness extracts checked Exoboot presenter functions and compiles
the geometry unit with local stubs and checked Skrillex GPU headers.
No EGL or GPU calls are made. It checks all 921,600 centers for both
Y-origin flags on the 1280 by 720 texture and on a crop at (57,38)
in a 1399 by 811 texture. Eleven coordinate tests, eight analyzer
tests and three collection tests passed locally. Two optional private G01
tests were skipped. The collection tests used the G08 source contract
with synthetic build and launcher hashes. No physical inputs were used.

## Check an independently verified collection

Retain the exact successful JSON stdout of **check_collection.py** with
its independent digest. This final report binds the original receipt
bytes and the complete accounting prefix through capture. A preliminary
client interval alone lacks these fields.

```sh
python3 -B coordinates/marker_source.py "$RECEIPT" "$PPM" "$P1_XFONT" \
  --interval "$VERIFIED_COLLECTION" --interval-sha256 "$COLLECTION_SHA256"
```

The check joins the exact receipt, canonical binding, full validation,
four ordered observations, selected import and P6 digest. It requires a
distinct post-client resource change and a later capture producer. It
searches for one complete glyph mask. Keep the receipt and P6 private.

| Exit | Interpretation |
|---|---|
| 0 | A unique stock mask follows the requested clockwise P6 mapping |
| 2 | Evidence is incompatible or no unique mask was found |
| 3 | A unique mask has a different orientation |

The end-to-end synthetic tests exercise all three exits. A reflected
mask returns 3 and identifies the anti-transpose. A different byte
encoding of the same receipt returns 2.

For logical pixel (x,y) in the crop at (a,b), the sampled texel is
(a+x,b+y) for flags 0 or (a+x,H-1-b-y) for Y_0_TOP, using the actual
texture height H. Rotation and GL row reversal predict native P6 column
719-y and row x. The requested window before borders spans columns
540 to 679 and rows 40 to 559. The analyzer calls the inverse mapping
ccw90. Compare the three ordered glyph corners to distinguish rotation
from reflection. A P6 alone cannot establish physical LCD orientation,
an active desktop, application execution or guest 3D acceleration.
