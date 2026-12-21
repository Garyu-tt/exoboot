# Native17 stock package with optional GPU submission statistics

This offline review compares a separate instrumented build with the
[G09 Native17 reference](../p1-g09-native17-physical-20261220/G09-START-1930.md).
The six [physical receipts](../p1-g09-native17-physical-20261220/g09-native17-physical-pins.json)
belong to the original build. They establish no hardware execution of the
instrumented candidate. A local package or CPU result cannot qualify a
desktop session, presentation or guest acceleration.

## Trust boundary

| Input | Commitment |
|---|---|
| Skrillex commit | `c84b347c01184a3dbbba8d80ca5927938fd53df8` |
| Source tree | `4d8f8d3e77996feb57293fb7e82d51b2f4163dee` |
| Reference builder | `b594cfb14e521227debcc96c226199a3a5ab37c4` |
| Diagnostic builder | `d2bd6466c747e2fbc1e256562ed82cb1d83dcfba` |
| Native source export | `88fe317ce0ca18b24fd23c41d4ed6b6f826d2ad3` |
| Public control record SHA-256 | `82e293b83c78e732f58d0a526fe29a3165ab2b40d140654ed6559fd01b1bc68d` |
| 668,464-byte reference runtime SHA-256 | `9ebe719a70107be986e2eee91edf9c30c4ab38beaea1dabac0bc8c7b0b903a41` |
| Reference source bundle SHA-256 | `ecde57732bd8d2157299705ab6bcfcfeb4aedb5f88b5ad7666d54ea5aa2f05e2` |
| Reference bundle receipt SHA-256 | `adaa2fcf1d9bbd511c8615aafda733a6457eba356560d79ff9cf461c79e7d416` |

The original source directory is `/var/tmp/skr-native17-g09-20261220-01`.
The verifier requires the original admission, launch, archive, independent
audit, runtime, manifest and commands. The six controls cover scalar moves,
TLS CALL, half stores, MOVUPS, MOVLHPS and byte rotates. The last joins
`rotate_byte_controls.aarch64` to `make/aarch64/x64_rotate_byte_regression`
and the 69-byte output for 9,312 USIR and 9,312 AArch64 cases. Each binary
size, binary SHA-256 and both stream hashes must agree with the corresponding
public record. The original reference is uninstrumented.

The [Skrillex regression](https://github.com/Garyu-tt/skrillex/blob/c84b347c01184a3dbbba8d80ca5927938fd53df8/tests/x64_rotate_byte_regression.c)
exercises `D2 C0` (ROL AL, CL) within the register matrix. The package check
binds the complete source bundle and ARM64 control binary by digest. It
requires both complete output lines. A matching two-byte substring in an
ARM64 file would establish nothing about guest execution. The
[G08 instruction attribution](https://github.com/Garyu-tt/skrillex/blob/c84b347c01184a3dbbba8d80ca5927938fd53df8/docs/evidence/p1-native17-xcursor-20261220/origin.json)
and the full XcursorImageHash loop check are separate evidence. A successful
G09 control receipt cannot establish where an application subsequently ran.

`inherit09.py` imports selected definitions from the SHA-pinned
[Native15 verifier](../p1-stock-native15-candidate-20261220/README.md) and
the G09 launcher's expected controls. Historical command-line entry points
are excluded. Keep the older installed1280 candidate, guest interval
checker and the G08 public records used by regression tests in their
original sibling directories. Use LF files and preserve library symlinks.

## Package review

The launch and preflight digests below cover files. The other three cover
the NUL-separated argument vectors for the two display objects and the
runtime link. The verifier checks the replay records in order, including
the argument counts and output digests.

| Input | Arguments | SHA-256 |
|---|---:|---|
| launch.json | — | `45752310c7711199b261de06db8eac35d4844a07ce01897cfcd761593193a09f` |
| Independent preflight source | — | `8323ed1402c8833e9ad5911deaa4bfd46b1cada2d67c81feb35f801e4ac8c12f` |
| nvgldemo_main.o | 28 | `9aba0203cf9a3026a5e893ff8e08fad60ee00f9bc206765aa53844ee4ab8f7fc` |
| nvgldemo_win_egldevice.o | 30 | `7e88485b5cddaa187d711081334c29c66eb07624ee9f3081397d4990e5fda8ef` |
| linux_direct16 | 132 | `7ddf3584dd56969966f502fa1d31268994604f96cadd84c89b92d094b0004a46` |

Use Python 3.10 or later in this directory. Set `EVIDENCE` to Exoboot's
`docs/evidence`, `REF` to `p1-runtime-probe-native17-20261220-01/build-01`
and `BUILD` to `work/gpu-submits-09/qualification-01/build-01`. Use the
actual absolute paths. The original reference parent contains
`source-admission.json`, `build-command.json` and
`native17-independent-package-audit.json`. The diagnostic build parent
contains the three builder sources, `launch.json`, `result.json`,
`verified.json` and `path-difference-01` with its two rebuilt display
objects, relinked runtime and replay receipt.

```bash
python3 -B -m unittest -q test_candidate09
python3 -OB -m unittest -q test_candidate09
python3 -B pins09.py | cmp - pins.template.json
python3 -B pins09.py "$BUILD"
```

The unfilled template fails verification. The measurement emits the
executable size and ten SHA-256 digests. Check them against independently
retained build evidence before using a reviewed file as `PINS`. Supply
its trusted digest as `PINS_SHA256`. Measuring a directory alone cannot
establish its origin.

```bash
bind=(--evidence "$EVIDENCE" --reference "$REF" --build "$BUILD"
      --pins "$PINS" --pins-sha256 "$PINS_SHA256")
python3 -B candidate09.py "${bind[@]}"
```

The verifier checks 156 inherited command outcomes and five additional
GPU diagnostics, 46 expected nonzero results, 322 stream digests, eight
library entries, all 31 archive members and the NUL-separated command
digests for three replay outputs. A package-only report has zero CPU controls.

## Optional CPU checks

Only the separate CPU control driver invokes QEMU. Use the original
ARM64 EGL and VirGL library directories, guest kernel, packed stock
initrd and compressed disk. Choose two fresh private destinations under
`work/stock09-local`. Each command creates its own destination and overlay.

```bash
for out in "$LEFT" "$RIGHT"; do
    python3 -B cpu_control09.py "${bind[@]}" "$EGL_LIB" "$VIRGL_LIB" \
      "$KERNEL" "$PACKED" "$BASE" "$out" || exit 1
done
python3 -B candidate09.py "${bind[@]}" --kernel "$KERNEL" --packed "$PACKED" \
  --base "$BASE" --left "$LEFT" --right "$RIGHT"
```

Each `cpu09.json` must bind the candidate binary and package to a distinct
raw runner log. Both controls must reach 262,144 instructions in 32 calls
without disk transfers or accounting faults. Five positive increasing
timings are normalized. The remaining bytes must match the established
SHA-256 `9fd2e0d6596b853bc5f94afd928e257dabfe034ec1b66aba9424886d21ebc14e`.
Any difference needs independent review. The proposed S36 vector is never
issued by this verifier.

All 17 tests passed with Python in normal and optimized modes. They use
public metadata and synthetic files, block process launches and substitute
a model for the CPU log join. A two-byte test double detects substitution
of `D2 C8`, `D2 C1` or `D0 C0` for `D2 C0`, even when the synthetic audit
is changed to match. The suite rejects every strict prefix of the 69-byte
stdout, swapped or repeated lines, incomplete command records and truncated
or non-increasing timing samples. Actual package measurements and independent
CPU runs require separate evidence.

## Candidate measurement on 20 December 2026

The [package review](pins09.json) binds a 668,536-byte ARM64 executable
to SHA-256 `1c6348d5547b4b0415cd146e0f88a628af53f9f1fa90b9b27fbf9a10a2589618`.
The stock reference is 72 bytes smaller. The diagnostic build completed
at 19:57:40 UTC. Independent compilation of both EGLDevice objects and
the link yielded identical bytes. GCC reported unused parameters in the
original sample. The combinations of arguments, exit codes and accepted
limits matched the 25 reference budget controls. The 17 synthetic tests
passed with and without Python optimization.

The [left](left.json) and [right](right.json) controls used QEMU Cortex-A57
and separate fresh overlays. They each stopped at 262,144 guest instructions
in 32 calls with zero disk transfers and zero accounting faults. Their raw
log digests differ. Normalization of the five clock fields gave the same
digest as the earlier CPU controls. The [pair report](report.json) hashes to
`9249d968e7989d17d8bf5bc2b5d1b6152326a84f489e345883fd0204c47915b0`.
The [S36 interval checker](../p1-stock-plasma-interval-20261220/check_interval.py)
binds this digest and excludes the G09 reference from submit measurements.

A local S36 draft with the new executable and G09 identities retained
the explicit unresolved-predecessor stop. The original guest argument
vector remained 1,040 bytes and matched the S36 proposal. Eighty-two
isolated BusyBox checks passed with simulated inputs. No S36 launch,
hardware use of this package, guest renderer, window or desktop is
established by these local tests.
