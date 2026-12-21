# Native15 stock candidate with optional GPU submission counters

This is a read-only extension of the [stock candidate](../p1-stock-installed1280-candidate-20261220/README.md)
review. The separately invoked CPU driver can create a **local QEMU**
control in an empty private directory. Neither operation authorizes a
physical launch. The unfilled [template](pins.template.json) always fails.
The earlier candidate, its hashes and its tests remain unchanged.

## Checked package and local results

The new diagnostic ELF is 668,536 bytes, 72 bytes larger than the
physical G07 executable. The native source commit is unchanged.
The stock controls use the separate GPU submission build. G07 has
no such counter and continues with its original executable.

* [Pinned build](pins07.json) SHA-256
  `8406366c6f3986aa8d6875af5c515b17459dca7cf11bc21bdad50850df3e7aa1`.
  The two path-dependent objects and the full runtime matched their
  rebuilt outputs. The replay receipt SHA-256 is
  `9d7559cafb6c855448365da6af790c5d85a4df47415f4712721892a3a917be87`.
  The replay compiler emitted unused-parameter warnings in the upstream
  EGLDevice sample. The byte comparison passed.
* The 25 separate budget controls matched Native15. The retained local
  report SHA-256 is
  `85038cdbdc5987e10b4395726f7d38fd4049120a2302188ac7faef9f7811b6d2`.
  All ten tests ran with the private inputs in both Python modes.
* [Combined report](report.json), [first CPU control](left.json) and
  [second CPU control](right.json) record the two independent early
  stops under QEMU user mode. Both stopped at the instruction limit
  after 262,144 instructions and 32 calls, with zero accounting faults
  and no guest disk transactions. All log bytes outside the five
  elapsed-time fields matched. The left and right receipts refer
  to distinct logs and separate empty overlays.

The counter is present in the new binary. These two CPU-only controls
never opened a graphics context. Actual guest rendering, submission
attribution and physical display remain open.

## Identities and trust boundary

* The [G07 record](../p1-g07-native15-physical-20261220/G07-START-1102.md)
  pins Skrillex `4e985fba8565c2a4dc59bc5fed15eabe93185793`, tree
  `839af90ffbcf328c72bf5f238849e2574e1dc863`, the uninstrumented
  668,464-byte program with SHA-256
  `507489d03991c78d26452307e45125c7698c2d9495db49ffce10e453e20383f9`
  and four ARM64 control binaries. Verification binds the local source
  admission, independent audit, archive, manifest, executable and those four
  controls to this record. No live target observations are used.
* The requested builder revision is Exoboot
  `d2bd6466c747e2fbc1e256562ed82cb1d83dcfba`. Its builder and diagnostics
  files have the [published hashes](../p1-installed-gpu-submits-20261220/README.md).
  The embedded Exoboot native source export remains
  `88fe317ce0ca18b24fd23c41d4ed6b6f826d2ad3`. These identities serve
  different roles. Equal tool digests identify file contents but cannot
  distinguish commits that contain identical files.
* The new package needs 156 inherited outcomes and five additional
  successful GPU checks, 46 expected nonzero results, 322 rehashed
  streams, eight unchanged library entries and all 31 archive members.
  The source bundle and export, compiler digests, CPU flags, installed
  layout, diagnostic controls and recorded invocation are checked against
  the reference. The integrated ARM64 executable must contain the submit
  v1 record and symbol. The new executable must differ from G07 and
  from the older instrumented Native14 stock package. The separate replay
  receipt binds three command argument digests, the compiler and outputs.
  Both rebuilt display objects and the relinked runtime must match.
* A trusted, separately reviewed digest of the completed pins file is
  required. A measurement of an arbitrary directory cannot establish
  its provenance. Retain the independent build audit and its receipts.
  This review reads the stored artifacts and does not rerun the compiler,
  the diagnostic builder audit or the physical controls.

## Offline use

Use Python 3.10+ and Linux filesystems with the original library symlinks
and LF sources. Run in this directory. `EXO_EVIDENCE` points to the
Exoboot `docs/evidence` tree, `G07_REFERENCE` to the original Native15
`build-01`, and `STOCK07_BUILD` to the new `build-01`. Keep the original
source admission, independent package audit and build command in the
parent of the reference. The parent of the new package must contain
`build_runtime.py`, `fixed_cache_diagnostics.py`, `native_source_archive.py`,
`launch.json`, `result.json`, the independent `verified.json` and
`path-difference-01` containing the closed replay and its receipt.
Keep build directories immutable during review.

```bash
python3 -B pins07.py | cmp - pins.template.json
python3 -B pins07.py "$STOCK07_BUILD"
```

Compare the measured fields independently with the closed build, pin the
reviewed LF JSON file as `STOCK07_PINS` and supply its previously approved
digest in `STOCK07_PINS_SHA256`. Keep these inputs outside the build.
Package-only output always has zero CPU controls.

```bash
bind=(--evidence "$EXO_EVIDENCE" --reference "$G07_REFERENCE"
      --build "$STOCK07_BUILD" --pins "$STOCK07_PINS"
      --pins-sha256 "$STOCK07_PINS_SHA256")
python3 -B candidate07.py "${bind[@]}"
python3 -B -m unittest -v test_candidate07
python3 -OB -m unittest -v test_candidate07
```

The tests use synthetic mutations and public metadata. The private
reference and package checks skip unless `G07_REFERENCE` and
`STOCK07_PINS` respectively are exported. No test starts QEMU.

## Separate CPU-only controls

Use the trusted matching ARM64 library directories, QEMU 10.2.1, the
original kernel, packed stock initrd, immutable compressed disk and
two new private Linux directories. The two optional invocations use
the original CPU-only arguments. No graphics, network, input, host RTC
or serial control is requested. The driver requires the original
five-timestamp normalization and checks all other log bytes against
`9fd2e0d6596b853bc5f94afd928e257dabfe034ec1b66aba9424886d21ebc14e`.
It rechecks the kernel inputs, expanded initrd, untouched COW, exit status,
empty guest output and unchanged base. A changed normalized digest is a
refusal requiring investigation.

```bash
for out in "$LEFT" "$RIGHT"; do
  python3 -B cpu_control07.py "${bind[@]}" "$EGL_LIB" "$VIRGL_LIB" \
      "$KERNEL" "$PACKED" "$BASE" "$out" || exit 1
done
python3 -B candidate07.py "${bind[@]}" --kernel "$KERNEL" --packed "$PACKED" \
    --base "$BASE" --left "$LEFT" --right "$RIGHT"
```

Each accepted directory includes a small `cpu07.json` linking the run to
the new executable, pinned package, QEMU and unnormalized output digest.
The verifier requires separate files, different raw timing records and
identical normalized bytes. These local receipts help detect accidental
reuse. They are not independent attestation of execution. A successful
262,144-instruction, 32-call stop only covers the initial CPU path.
The proposed S36 vector is checked by the existing verifier. No physical
memory, device ownership, COW mount, desktop, GPU submission, rendering
or display result follows.
