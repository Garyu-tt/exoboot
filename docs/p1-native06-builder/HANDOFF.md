# Native06 builder and artifact handoff

The pinned build completed successfully on 2026-12-18. Its independent audit
accepted all mandatory gates and the exact payload, with page-rounded transfer
allocation 20,217,856 bytes. See the
[final artifact handoff](../evidence/p1-native06-build-20261218/HANDOFF.md)
and adjacent accepted report and auditor. Root supplied the frozen published
pins before the build. No Switch/deployment action belongs to this lane.
The preparation record below is historical, not the final build status.

## Historical builder preparation

Isolated worktree: `/workspace/scratch/bbd0941aa1fa/exoboot-native06-builder`,
branch `feat/native06-continuation-gates`, base Exoboot984e094. The native05
builder, source checkout, output directory and accepted artifacts were not
modified. No laptop build, Switch, USB, serial or deployment operation belongs
to this preparation.

**Do not start the full build until root supplies the final published Skrillex
commit/tree and Exoboot builder commit/hash.** A branch head or an agent's
intermediate commit is not a substitute. The intended new source combines the
qualified SSE/host-clock changes, PF continuation fix and bounded final fault
diagnostics; its final integrated identity is still owned by root.

## Mandatory new experimental-profile gates

All six units compile from the exact frozen checkout using the same five
experimental macros as the runtime, `-UNDEBUG`, and both freshly built AArch64
numeric libraries. Their target binaries are hashed into the new
`continuation_gates` receipt/manifest field. Build timeout360s and execution
timeout120s match the existing bounded CPU controls. Each required marker must
occur exactly once; missing, duplicated, substring-only or reference-only
output refuses packaging.

| Unit target under `make/aarch64` | Required evidence |
|---|---|
| `x64-pf-continuation` | Explicit reference and native recovery/retry-guard PASS lines |
| `x64-sse-address` | `native=0 atomic=2800 recovery=120 priority=160 PASS`; doubled counts cover both ARM runners |
| `x64-tsc-clock` | Explicit reference and native partition/wrap/provider PASS lines |
| `replay-host-clock` | Five guest HLT/provider controls in each runner, plus final coherent-clock PASS |
| `linux-replay-fault-report` | Captured-state, independent delivery-record and status-filter PASS |
| `linux-replay-code-fingerprint` | Original ELF bytes, bounded executable window and no-MMIO/A-D/state-change PASS |

The exact PF markers are:

`Page-fault continuation reference: recovery and precise retry guards PASS`

`Page-fault continuation native: recovery and precise retry guards PASS`

The old before-fix witness is explicitly insufficient. At preparation time the
PF agent's candidate is f9bd549, with host/UBSan/default regressions complete. The SSE agent subsequently
reported both exact full-profile AArch64 continuation markers and the existing
ARM fault/privilege/interrupt controls passing; its final receipt is being sealed. The bounded diagnostic
follow-up18b0d67 adds the captured `pf-no-progress` field without changing the
agreed unit markers. These are coordination references, not final build pins.

## Newly linked runtime checks

The builder also compiles a fresh `linux-replay-host-clock-test` fixture with
the same profile, then runs the existing clock CLI suite in native mode against
both that fixture and the actual integrated ELF. Private shell wrappers only
prefix the binaries with QEMU and preserve argv exactly. The suite checks
opt-in/default behavior, guest I/O, bounded HLT, EINTR and clock/wait failures.
Both exact CLI PASS lines are mandatory. The runtime remains in deterministic
retirement-clock mode unless its caller explicitly selects host monotonic time.

Four additional tiny guest controls execute a real unmapped store with host
seed enabled: normal/profile16 RAM layout, each with explicit diagnostics off
and on. They require the genuine guest metadata output and interrupt-fault stop,
exactly one of each of the six captured fault-record lines only when selected,
the captured CR2 address, and no general register/operand dump. These checks
qualify the final linked diagnostic path; they do not boot Linux or print seed
bytes. Only the named output properties are claimed.

## Preserved controls and inputs

Existing original-loader default/probe, MSR84/7, reciprocal59160/23664/72,
SSE startup/default, disabled-CET, MMIO/input/GPU/net/block, RNG, runtime-stat,
loader and synthetic CLI controls remain. The old separate fingerprint run
is avoided only for the experimental profile because its exact same unit is
now freshly compiled and checked with the full profile above. Conservative
defaults retain their previous control. No cache observer is enabled.

The explicit two-way cache retains128 slots,64KiB each and the8MiB executable
arena, with its existing selected-cache prefix/A-bit-alias gate. Default cache
selection remains direct. Every new build starts with a fresh output/make
directory, recompiles the numerical libraries and runtime sources/objects, and
binds all commands to the exact clean source commit/tree. The native adapter
archive remains unchanged:

- `native-source.tgz`:13,454bytes,
  SHA256 `c4e33f0a47824302d2964f69342825d50c8d4ec5356a8b9d5f1c0c7ac2e97ff0`.
- `native_source_archive.py`:4,428bytes,
  SHA256 `54185802ea7cb699ef1e7b36f3ff4956eb1fd4f201169d537011ad6afa2dea8a`.

Use the existing explicit capture-specific archive argument when root freezes
native06. Capture remains disabled during ordinary qualification and packaging.
The new records still declare no release CPU qualification, whole-guest boot,
physical execution, KDE acceptance or physical performance result.

## Offline validation only

`tests/native06_builder_gates.py` passes40 small controls on the actual extracted
builder helpers and literal target contract. It checks all five macros and both
libraries, exact marker acceptance and rejection, command-failure propagation,
rejection of the old PF witness, and actual shell argv forwarding with spaces
and metacharacters. Make/QEMU are mocked in this test; its one real subprocess
only records argv. `offline-gate-controls.json` retains every case and exact
builder/test hashes. Builder CLI help and syntax validation also pass.

These results do not claim the new AArch64 gates or integrated runtime have
already passed. The final pinned build must execute every mandatory control;
an actual failure must retain its attempt and must not be converted to a pass
by editing a frozen source checkout or skipping a gate.


## Independent review and frozen builder identity

The SSE agent reviewed the final production delta read-only and found no
blocker: the five-flag/two-library builds, exact once-only markers, quoted QEMU
wrappers, opt-in clock behavior, real-store diagnostic controls and retained
cache/release boundaries are coherent. The reviewer did not execute or modify
the builder. Frozen builder SHA256:

`6ae5f2ff0acf353bd5a5b9d9f2d447c9776997d0fae802a125645e83821077be`

The builder preparation can now be integrated and published by root. The final
source and builder pins must still be supplied before native06 starts; the
isolated ARM unit pass does not replace the required fresh full package gates.
