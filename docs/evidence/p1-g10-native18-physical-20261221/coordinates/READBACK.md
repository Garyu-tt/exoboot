# Linking G10 wide-y to a composed marker

This local adapter consumes the **exact stdout of the frozen G10
`check_collection.py` CLI** after successful replay. The shorter
`verify_g10_client_interval.py` report lacks the receipt and accounting
checks. The adapter opens no socket, reads no private runner or serial log,
and issues no request. The input files stay private. The result contains
only digests, geometry, scope flags and the capture producer.

## Trust boundary

Keep three independently checked SHA-256 values for the completed reader
contract, the actual anchored proof configuration and the review stdout
including the trailing LF. Use the same config as the successful review.
The source freeze, original observation and review must already be trusted.
Arbitrary JSON and hashes supplied by the same unknown party cannot prove
provenance. The adapter does not independently replay the raw evidence or
attest hardware. The inner marker object's `interval_verified=false`
describes the standalone pixel checker. The outer
`sealed_collection_linked=true` records a successful join.

Provide canonical absolute paths with no symlinks. The sealed
`marker_source.py` may be adjacent to this adapter or in
`../g10-geometry/`. It is checked against SHA-256
`f883a50f979942ce3ad09f97ab117ff8eb5ce7da152ed64003087306a1cf877b`.
Generated G10 modules are never executed by the adapter. The G10 nonce
comes from the unique assignment in the sealed binding source.

```sh
python3 -IB readback_geometry.py \
  --contract "$CONTRACT" --contract-sha256 "$CONTRACT_SHA" \
  --binding-source "$FROZEN_READER/g10_binding.py" \
  --config "$CONFIG" --config-sha256 "$CONFIG_SHA" \
  --review "$COLLECTION_STDOUT" --review-sha256 "$COLLECTION_SHA" \
  --collected "$COLLECTED" --font "$G10_XFONT"
```

The adapter reads only `receipt.json` and the five files in its static
manifest. It joins the fixed Native18 779-byte wide-y argv digest, launcher
and runtime pins, host boot, supervisor, runner and server identities,
observer identity digest, owner and anchors. It binds the four ordered
post-setup observations, the successful client dispatch, the later resource,
the request, the readback and the publication. It checks all five nonce
rows, the G10 seal and the exact capture intent. It requires the selected
resource import, virtual view, open record and JSON to agree. Metadata
alone cannot identify the texture dimensions or Y storage origin.

Exit 0 requires the complete 71-cell stock marker with a unique 32-digit
nonce and the requested vertical reflection. Exit 3 preserves a complete
marker at a different orientation. Exit 2 covers all other refusals.
Certain cropped nearest-neighbor views make distinct hexadecimal glyphs
identical. An ambiguous digit prevents confirmation. The matcher does not
mask a cursor or estimate obscured text. No exit establishes downstream
LCD orientation, guest 3D acceleration or a particular client process.

## Reproducible tests

Use the original 182,152-byte Ubuntu libXfont2 file and Python 3.10+.
In this layout the font is a separate read-only file and no library is
loaded into the process.

```sh
sha256sum -c SHA256SUMS
G10_XFONT="$FONT_PATH" nice -n 19 python3 -B -m unittest -v test_readback
```

The seven local tests keep arrays in memory. They cover independently
changed seals and files, duplicate JSON members, stale identity, observer
and owner changes, publication scope, snapshot order, accounting gaps,
request bytes, nonce, crop, origin, metadata, readback counters, wrong
orientation and occlusion. Several controls recompute outer fixture
hashes so inner inconsistencies reach the intended checks.

For the optional joined regression put `readback_geometry.py`,
`interval_fixture_check.py`, `marker_source.py` and `test_marker.py` in
the G10 test package's `coordinates/` directory. From that package run
the following with a new disposable local work directory and the synthetic
G10 test suite. The three extra cases exercise its actual frozen test
reader, mock collection and marker comparison. The test runner removes
the temporary synthetic data.

```sh
G10_XFONT="$FONT_PATH" nice -n 19 python3 -B exercise_g10_reader.py \
  --controls . --evidence "$PUBLIC_EVIDENCE" --workdir "$DISPOSABLE" --with-coordinates
```
