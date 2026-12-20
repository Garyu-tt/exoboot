# G07 source coordinates and captured marker

The local guest command template requests a 520 by 140 xmessage window at
(40,40). The 71 fixed-font cells span 426 by 13 pixels. The G07 marker mask
has 1,001 ink positions, including 560 in its 32-character suffix. This is
a property of the planned string and original font. No captured content or
actual origin is implied.

## Local CPU tests

Run from the parent evidence directory in a Linux checkout. Use absolute
paths for SKRILLEX_ROOT, the original Ubuntu libXfont2 in P1_XFONT and
a fresh analyzer destination. The generator verifies the original G03
source and the two G07 result seals. There is no dependency on a live
display or service.

~~~sh
export SKRILLEX_ROOT P1_XFONT
python3 -IB prepare_panel.py "$FRESH_ANALYZER"
export G07_ANALYZER="$FRESH_ANALYZER/panel_geometry.py"
sh coordinates/check.sh
PYTHONPATH="$PWD" python3 -B coordinates/interval_fixture_check.py
(cd "$FRESH_ANALYZER" && python3 -B -m unittest -v test_panel_geometry)
~~~

The optional G01_SAMPLE and P1_ROOT tests require separately retained
historical inputs. Leave both unset for the standard local checks.

The reviewed font SHA-256 is
34df45302c6f25030ef0f0b523e3a76e60a14d75fab78c09b535d46212c24ef7.
The client command is 576 bytes with SHA-256
d6bd2169b64e912fd005b4c030fa390f7f307d4f4bccaad444a6c7a263c8226d.
The xorg.sh template SHA-256 is
c28257f783b9532a283d68a84654ebbf9757aafa281f07ced370d8c4370c266d.

The source harness extracts verified presenter functions and compiles them
with the real geometry C unit and local stubs. It checks every one of the
921,600 centers for both possible Y-origin flags, using the whole 1280 by
720 texture and a crop at (57,38) in 1399 by 811. It executes no EGL or GPU
operations. Nine coordinate tests and eight analyzer tests passed.
Two optional tests requiring the private historical G01 capture were skipped.
The separate cross-check passed against the verifier's synthetic collection.
The replayed binding and selected texture matched. The two-colour fixture
failed the glyph check as expected. The verifier used in that check had SHA-256
c02086edb0ccaac38447a3cf1a0df36bdac9a05df436d3cc32df93eb8180385d.

## Interpret the directions

For logical pixel (x,y) inside the visible crop at (a,b), the sampled texel
is (a+x,b+y) with flags 0, or (a+x,H-1-b-y) with Y_0_TOP, where H is the
actual texture height. Clockwise rotation and reversal of GL readback rows
predict P6 column 719-y and row x. The requested window before borders spans
columns 540 through 679 and rows 40 through 559. The analyzer labels the
inverse operation ccw90. Inspect the selected import and crop for the exact
frame first. Another resource can have a different storage orientation.

Use three ordered corners or two signed axes. A negative signed area in
matching top-origin coordinates indicates reflection. A positive area is
consistent with rotation. If the unique P6 marker is correct but an
independently attributed panel photo disagrees, inspect the path after
composition, including EGLStream consumption and the output plane. A P6
readback by itself cannot establish panel orientation.

## After independently verified collection

Use the exact JSON stdout from verify_g07_client_interval.py with the
reviewed config seal, all four ordered observations, collection and
publication. Preserve its digest separately. This check requires phase
collected, the binding digest and validation digest from that verifier.
Use the original retained receipt and PPM from the same collection.

~~~sh
python3 -B coordinates/marker_source.py "$RECEIPT" "$PPM" "$P1_XFONT" \
  --interval "$VERIFIED_INTERVAL" --interval-sha256 "$INTERVAL_SHA256"
~~~

The check joins the canonical binding and full validation object, including
the import and frame, to the independently replayed report. It checks the
post-client resource boundary and capture order before looking for a single
complete glyph mask in the original P6. It emits only digests, producer,
geometry and counts. Keep collection data private. Status 0 means the
expected clockwise P6 mapping. Status 2 means incompatible evidence or
no unique marker. Status 3 indicates a unique different mapping.
The reader depends on the independent report and its trusted digest.
It cannot attest physical provenance, an LCD image, a running desktop
or guest acceleration.
