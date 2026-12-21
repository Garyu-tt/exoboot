# G12 virtual marker geometry

Offline pixel comparison only. No G12 nonce, frame, device observation,
photograph or success claim ships here. The test data are transient arrays.
The stock font library stays outside this directory.

## Reproduce the synthetic controls

Use Python 3.10+ and the original 182,152-byte Ubuntu libXfont2 file.
The checker pins SHA-256
`34df45302c6f25030ef0f0b523e3a76e60a14d75fab78c09b535d46212c24ef7`
and the decompressed 6×13 PCF digest. It reads bytes without loading the ELF.

```sh
sha256sum -c SHA256SUMS
G12_XFONT="$FONT_PATH" nice -n 19 python3 -B -m unittest -v test_marker
```

The eight tests include an independent floating-point sampling oracle,
eight normalized orientations, both source origins, a nonzero crop, RGB
tolerance limits, malformed metadata, an occlusion, duplicates, partial
text, solid and striped backgrounds, digest rejection, a one-digit change
and an exact nearest-neighbor alias. Tests never save synthetic frames.

## Consumer interface

Only supply inputs from the independent collector and interval verifier.
Bind the exact reviewed P6 digest, full guest command including nonce,
selected view, matching producer and consumer, import IDs, source flags,
texture dimensions and crop to the same observation. The input flags belong
to the scanout. Cursor flags and a matching output size cannot select them.
The collector must independently check the virtual capture schema,
rotation 0, chosen `flip_y`, filter policy, requested profile and frame order.
The old G09 receipt and 90° provenance checks are specific to their build.

```sh
python3 -IB marker_source.py "$P6" "$G12_XFONT" \
    --ppm-sha256 "$DIGEST" --nonce "$G12_NONCE" --expected wide-y \
    --texture "$TW" "$TH" --crop "$L" "$T" 1280 720 --flags "$FLAGS"
```

The input must be canonical 720×1280 P6 with LF line endings and top-first
RGB8 data. The nonce is exactly 32 lowercase hexadecimal characters. The
reported hash covers its ASCII bytes. The other profile is `wide`.

| Exit | Meaning |
|---|---|
| 0 | All marker pixels and the unique nonce agree with the requested orientation |
| 2 | Invalid input, absent or multiple prefixes, ambiguous or incorrect nonce, incomplete or obscured line |
| 3 | Complete marker and unique nonce at a different orientation, including the legacy 1:1 quarter turn |

Only `result=matched` and exit 0 pass the geometry check. No exit establishes
the identity of the boot, a mapped application, physical orientation,
hardware acceleration or camera pairing. The caller must enforce the
independently reviewed digest and verified metadata. An attacker-controlled
digest of a supplied frame adds no provenance.

## Measurement model

The unchanged G02 marker is the 39-cell prefix starting with `G02 original`
plus the reviewed 32 digits. Its full line is 426×13 logical pixels. The
G03 through G09 search rectangle allows integer origins x=40…136 and
y=40…169 inclusive. The checker requires white on #102040 including a
blue guard pixel where the bilinear footprint crosses the text boundary.
It models RGB8 channel interpolation in encoded values. Each measured
channel must agree to within three levels. This tolerance is a declared
synthetic bound. Hardware filter precision and the actual application's
colors remain unverified. A substituted font, different colors, a wrapped
line or cursor overlap can prevent a match. No pixels are removed or
replaced to accommodate a cursor.

For `wide-y`, guest edge coordinates map to (9x/16,1280−16y/9).
For `wide` the second coordinate is 16y/9. Y_0_TOP affects only storage
indices. The analyzer undoes the orientation before sampling. The virtual
full texture uses GL_LINEAR with ideal horizontal and vertical source
positions (i+½)16/9−½ and (j+½)9/16−½. Integer weights have denominators
18 and 32. A full-size guest crop from a larger texture uses GL_NEAREST.
Axis-swapping control orientations have exact 1:1 centers. Projected
anchors are continuous edge-based centers, not unique recovered texels.

After finding one complete prefix among all eight orientations, every
nonce cell must independently select one of 16 hex glyphs using only
footprints inside that cell. A final RGB check includes all cross-cell
samples and background over the complete line. Ink counts refer to the
original PCF, and sample counts refer to the projected raster.

**Why a nearest-neighbor match can be inconclusive.** The 16 horizontal
and nine vertical alignments give 17,280 unordered hex pairs per filter.
For linear filtering the smallest maximum red-channel difference within
an isolated glyph is 29, above twice the tolerance. For nearest filtering
198 pairs are identical. When the character's guest left edge modulo 16
is 1, 3 or 10, the sampled columns 1, 3 and 5 alias 6/8/9 and b/c/d.
Phases 6, 8, 13 and 15 also alias c/d. The checker reports
`ambiguous_nonce` even if one of the alternatives is the requested nonce.
The reported view describes the composed buffer only.
