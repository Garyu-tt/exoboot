# Native16 stock package with optional GPU submission statistics

This is an offline comparison with the five [G08 control receipts](../p1-g08-native16-physical-20261220/g08-native16-physical-pins.json).
The public Native16 reference is a 668,464-byte ARM64 program without
GPU_SUBMITS. The separate candidate must add the v1 counters. The checks
do not authorize a physical run or establish a session or guest rendering.

## Trust boundary

The source is Skrillex `19768100914f53e569cf37faef57a68dd1af2186`, tree
`01722923785318ffa17320880594a278dbf4f7df`, at
`/var/tmp/skr-native16-g08-20261220-01`. The reference builder is Exoboot
`b594cfb14e521227debcc96c226199a3a5ab37c4`. The diagnostic builder is
`d2bd6466c747e2fbc1e256562ed82cb1d83dcfba`. Its sealed native source
export remains `88fe317ce0ca18b24fd23c41d4ed6b6f826d2ad3`.

The G08 physical record is pinned to
`27a0dccdf66db20deb7195400f5a52a237dfb059f28dff96c6a2aa6d2ff8a63d`.
The original admission, launch, independent package audit, archive, runtime,
manifest and commands have independent pins. The verifier compares each
local ARM64 control and its recorded stream hashes to the public control.
The expected stdout bytes come from the sealed G08 release definitions.
The fifth control uses `x64_movlhps_regression` and
`movlhps_controls.aarch64`. No physical check is repeated.

`inherit08.py` reads only allowlisted, SHA-checked definitions from the
[Native15 verifier](../p1-stock-native15-candidate-20261220/README.md) and
the G08 launcher generator. The Native16 modules supply their own identities,
five-control comparison, launch and replay hashes, receipt names and schemas.
Historical command-line entry points are excluded. Keep these sources and
the original installed1280 candidate and interval verifier in their sibling
evidence directories. Use LF source files and Linux filesystems with the
original library links intact.

## Package review

Run in this directory with Python 3.10 or later. Set `EVIDENCE` to the
Exoboot docs/evidence directory, `REF` to the original Native16 build-01
and `BUILD` to the completed gpu-submits-08/qualification-01/build-01.
Keep the original source-admission.json, build-command.json and
native16-independent-package-audit.json beside the reference directory.
The diagnostic build parent contains the three builder files, launch.json,
result.json, verified.json and path-difference-01 with the replay receipt,
both rebuilt display objects and the relinked runtime.

```bash
python3 -B -m unittest -q test_candidate08
python3 -OB -m unittest -q test_candidate08
python3 -B pins08.py | cmp - pins.template.json
python3 -B pins08.py "$BUILD"
```

The unfilled template fails. The measured fields include the binary size
and ten SHA-256 values for the executable, manifest, archive, commands,
checksums, audit, bundle receipt, launch, result and independent review.
Compare these values to independently retained build evidence. Store the
reviewed JSON separately as `PINS` and supply its exact trusted file digest
as `PINS_SHA256`. Rehashing an arbitrary directory does not establish origin.

```bash
bind=(--evidence "$EVIDENCE" --reference "$REF" --build "$BUILD"
      --pins "$PINS" --pins-sha256 "$PINS_SHA256")
python3 -B candidate08.py "${bind[@]}"
```

The command checks 156 inherited outcomes and five new GPU controls,
46 expected nonzero results, 322 stream digests, eight library entries
and all 31 archive members. It also checks the three NUL-separated command
digests for the object and runtime replay. A package-only report has zero
CPU controls.

## Separate opt-in CPU controls

Only the separate CPU driver may invoke QEMU. Supply the original ARM64
library directories, kernel, packed stock initrd, unchanged compressed
disk and two **new** private destinations. The command shape and existing
normalization oracle are unchanged.

```bash
for out in "$LEFT" "$RIGHT"; do
    python3 -B cpu_control08.py "${bind[@]}" "$EGL_LIB" "$VIRGL_LIB" \
      "$KERNEL" "$PACKED" "$BASE" "$out" || exit 1
done
python3 -B candidate08.py "${bind[@]}" --kernel "$KERNEL" --packed "$PACKED" \
  --base "$BASE" --left "$LEFT" --right "$RIGHT"
```

Each `cpu08.json` must bind the new binary, package and independent raw
log. Both CPU controls must stop at 262,144 instructions and 32 calls with
no disk transactions or accounting fault. All bytes outside five time
fields must match normalized SHA-256
`9fd2e0d6596b853bc5f94afd928e257dabfe034ec1b66aba9424886d21ebc14e`.
Any difference requires review. CPU-only runs cannot qualify the GPU.

The ten local unit tests use public metadata and synthetic inputs. They
exercise the control receipt join with a stub for engine results and never
start a compiler, guest or QEMU.

## Local measurements on 2026-12-20

The [measured package](pins08.json) has SHA-256
`bf8ee892a6252ce2d5ba1a5c9223cd9572d055e40e9c0ec4b85d8fe290a3e96f`.
The separate ARM64 executable is 668,536 bytes, 72 bytes larger than
the G08 reference. Its SHA-256 is
`cf842a4d4f7721aa663f188078007f66d289011bffccff9f963f690be3beb938`.
The production of the archive finished at 15:12:35 UTC. The initial local
audit looked for two existing control outputs in the wrong directory.
After correcting that input location, independent replay of both EGLDevice
objects and the final link matched all three outputs byte for byte.
The 25 runtime budget checks passed.

The [first](left.json) and [second](right.json) controls used separate
fresh overlays and QEMU A57. Each reached 262,144 instructions in 32 calls.
The raw runner digests differ. Both normalized logs match the established
digest above. Reads, writes and accounting faults were zero.
The [combined result](report.json) has SHA-256
`6894d821f99af30fa3b224c948f8a8243cadcb0475b5cce19671fc4854224733`.
The five hardware receipts refer to the uninstrumented G08 reference.
The S36 argument vector is a local proposal. Deployment, stock boot,
desktop, display and guest acceleration remain unverified.
