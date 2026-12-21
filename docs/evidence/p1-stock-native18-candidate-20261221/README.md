# Native18 stock candidate review

This repository-side verifier distinguishes the archived G10 reference
from a separate, optional submission-counter package. The G10 runner
has 668,432 bytes, SHA-256
`9249d6026ca55a9f921cdcc647166d8ac8c8ef567ce50d311aea79c7d322a015`.
Its seven physical control receipts belong to that reference. A successful
review of another package confers no physical result or launch permission.

## Reproduce the offline tests

Use Python 3.10+ in this directory. Keep the public Native15 and
installed1280 candidate sources, Native17 records, G10 control record and
launcher definitions, the guest interval parser and the original seven
public Exoboot C/H sources at their reviewed locations. Only selected
definitions from pinned older modules are imported. The tests use
temporary synthetic files, block process creation and require no private
package.

```sh
sha256sum -c SHA256SUMS
python3 -B -m unittest -q test_candidate10
python3 -OB -m unittest -q test_candidate10
python3 -B pins10.py | cmp - pins.template.json
```

All 20 tests passed in both Python modes. The controls include altered
or truncated IMUL output, stale receipts, missing entries, wrong builder,
header or provenance changes, adapter flag placement, replay arguments,
timing bounds and reuse of CPU evidence. The test of synthetic flags and
binary tags substitutes source file reads. The independent closed reference
check below uses the actual seals.

## Closed reference only

Set `REF` to the absolute path ending in
`p1-runtime-probe-native18-20261221-01/build-01`. The reference validation
requires the original admission, launch, builder, package audit, archive,
native sources, runtime, commands and seven compiled control files.

```sh
python3 -B - "$REF" <<'PY'
import sys
from pathlib import Path
import candidate10 as c
m = c.binding(c.EVIDENCE, Path(sys.argv[1]))
print(len(m['commands']), len(c.CONTROLS), c.wide_target(c.legacy(c.EVIDENCE)))
PY
```

The closed G10 check returned 156 commands and seven controls. The
proposed S36 target retains 30 arguments, the expanded stock initrd, a
fresh 128 MiB COW, two input devices and no network. Only word 24 of
the historical S36 proposal changes to `--gpu-output=720x1280:0:wide-y`.
The 1,046-byte NUL-separated vector hashes to
`5693e18403d864f8a50b65c9b91aa8793bc124a651aac06b655dff6aa0eff76f`.
The historical checker validates the original vector. The new exact
target is checked separately and is never issued.

## Separate package review

The seven-file immutable base remains unchanged. Both manifests must
identify the same eight derived files and the same display patch. Only
`overlay.base_builder_sha256` changes inside `exoboot_source`, from
`36993d7a…` to `93053358…`. The corresponding complete derived builders
are `318cd146…` and `36710e96…`. The verifier checks the native selection,
header and object seals, both copies of the provenance, the exact virtual
binary markers, the integrated submit flag and its placement on both
GPU adapters. The separate preflight report must bind reviewer SHA-256
`b2a9b0f37b2b47e91b91321c18b277e4ab371104f053889a79e2672e88f3ab2b`.

For a completed candidate, `BUILD` ends in
`gpu-submits-10/qualification-01/build-01`. Its parent contains
`recipe.json`, the builder sources, launch, result and verification
records, and the three replay outputs under `path-difference-01`.
Measure with `python3 -B pins10.py "$BUILD"` and verify all eleven
measurements independently. The blank template intentionally fails.
Provide the reviewed JSON as `PINS` with its independent `PINS_SHA256`.

```bash
bind=(--reference "$REF" --build "$BUILD" --pins "$PINS" --pins-sha256 "$PINS_SHA256")
python3 -B candidate10.py "${bind[@]}"
```

Package-only review reports zero CPU controls. The optional
`cpu_control10.py` is the only QEMU entry point. Its arguments are
the same binding options followed by EGL library directory, VirGL library
directory, kernel, packed stock initrd, compressed disk and a new private
CPU-only output directory. It records `cpu10.json`. To review two
independently completed controls, supply all five additional paths.

```bash
python3 -B candidate10.py "${bind[@]}" --kernel "$KERNEL" --packed "$PACKED" \
  --base "$BASE" --left "$LEFT" --right "$RIGHT"
```

The CPU controls exercise no GPU. Their purpose is to verify the
262,144-instruction, 32-call CPU baseline and distinct fresh evidence.
Any future Plasma interval requires a separate parser and positive
binding to the reviewed candidate report, real runner, wide-y opening
records and verified session. Device counters alone cannot identify
an application or demonstrate accelerated rendering.
