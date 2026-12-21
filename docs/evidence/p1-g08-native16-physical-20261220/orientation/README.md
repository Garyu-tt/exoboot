# G08 conditional orientation review

This offline helper joins two independently reviewed JSON outputs and checks
what would be geometrically possible with the advertised guest mode unchanged.
It opens no input pixels. Its output cannot authorize a physical change.

## What already exists

All source paths refer to Exoboot. G03, G07 and G08 mean the corresponding
`docs/evidence/p1-g*-native*-physical-*` directories.

* G03 `g01-glyphs.json` reports zero mismatches at 3,317 ink positions for
  `native_to_guest=ccw90`. G01 has no paired panel measurement here.
* G03 `G03-PANEL-2238.json` and `G03-LCD-2238.md` attribute all 26 rows more
  strongly to G03 than G02. The approximate guest mapping is `(u,1-v)` in
  D-pad-at-top portrait, `(1-v,1-u)` in handheld landscape. There is no
  same-frame G03 readback. G07 `G07-CLOSURE-CHECK.md` records no capture request.
* G08 `prepare_panel.py` reuses the G03 analyzer and its tests. The tests already
  separate eight normalized orientations on skewed, noisy synthetic masks,
  reject missing or duplicate markers and check 64 compositions. G08
  `coordinates/README.md` describes the CPU harness for every 1280 by 720
  pixel center, both storage origins and an offset crop.

Run here with the public tree at `../../exoboot`.

```sh
sha256sum -c SHA256SUMS
nice -n 19 taskset -c 0 python3 -B -m unittest -v test_orientation_review
```

The suite loads the pinned G08 analyzer and upstream tests in memory. It disables
both private input hooks. Six new tests include all 32 distinct readback and
panel pairs using independent corner permutations. Synthetic outputs are transient.

## Future evidence procedure

1. Follow G08 `coordinates/README.md`. Verify the complete collection first,
   retaining its exact digest. Run `coordinates/marker_source.py` on that
   collection and record exact JSON stdout. Stop on exit 2. Exit 3 preserves a
   measurable discrepancy in the composed buffer. Exit 0 agrees with the request.
2. Independently confirm the same stable scene, marker, producer interval and
   capture identity on the physical view. Record the original camera digest,
   decoding procedure and decoded digest privately. Preserve camera pixel order,
   avoiding EXIF auto-rotation, mirroring, crop and rescaling. Mark LCD edges
   TL TR BR BL in **handheld landscape** with the D-pad on the left. Never sort
   those corners by camera coordinates. Reject uncertain pairing or calibration.
3. Use the generated G08 `panel_geometry.py xmessage` on the exact same P6 and
   stock font library, supplying the decoded canonical RGB8 P6 via `--photo`
   and eight measured numbers via `--corners`. Retain the successful JSON bytes
   and independent digests for both reports. Do not publish private images.
4. Compare the two reports. The digests below must come from the reviewed record.

```sh
python3 -IB orientation_review.py "$MARKER_JSON" "$PANEL_JSON" \
  --marker-sha256 "$MARKER_DIGEST" --panel-sha256 "$PANEL_DIGEST"
```

Exit 2 means hold. Exit 0 reports only a conditional comparison. The helper
checks the common frame digest, glyph origin and TL TR BL anchors, crop, storage
origin, 71 cells, 980 ink positions, 539 nonce positions, eight scores, minimum
correlation 0.55 and margin 0.18. Pixel pairing, camera calibration, coverage
outside the marker and a stable downstream transform remain independent checks.

## Interpretation

Let N map guest to top-first native P6. H maps guest to normalized handheld
landscape. The inferred downstream mapping is D = H ∘ N⁻¹. A compensating
guest-to-P6 map would be D⁻¹ only if D stayed constant. Three ordered corners
distinguish handedness. A rotation preserves signed area and a reflection reverses it.

| Condition | Next check |
|---|---|
| N differs from clockwise 90° | Audit guest pixels, crop, Y_0_TOP, projection and row reversal first. |
| N agrees and H is upright | Preserve the mapping. |
| N agrees and H is rotated 180° | A 270° trial could correct this case and retain the mode. Repeat the paired measurement before accepting the change. |
| N agrees and H is any other transform | Check LCD corner order, camera mirroring, mode, scaling and the output plane after capture. No angle follows. |

If a future **paired** result reproduced N = `(1-v,u)` and H = `(1-v,1-u)`,
D would be `(x,1-y)` in handheld landscape or `(y,x)` in D-pad-at-top portrait.
That requires a different axis order and parity. G01 and G03 alone cannot
establish that pair or identify a faulty component.

`tools/p1/native-virgl-presenter.c` lines 278–287 and 307–330 handle the texture
and shared cursor geometry. Lines 337–353 read before swap and 98–109 reverse
rows for P6. With the requested projection a guest pixel `(x,y)` lands at
`(719-y,x)`. `native-output-device.c` lines 19–37 check current-mode setup
and surface size without measuring the physical plane transform.
Presenter lines 525–526 advertise 1280 by 720 on a 720 by 1280 surface only
at 90° and 270°. At 0° or 180° they advertise 720 by 1280. Even forcing
the old guest size gives scale 0.5625, a 720 by 405 quad and vertical offset
437.5 by `native-presenter-geometry.c` lines 6–15. Any geometry change must
recheck the cursor, clipping and inverse coordinate mapping separately.
