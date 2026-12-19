# Optional dense-cache diagnostics integration

## Status and scope

This is a reviewable source change for a future explicitly selected build.
No integrated runtime was built, packaged, installed or executed by this work.
The original Ubuntu, the frozen native09 artifact and its running S35 trial are
outside this change. This does not qualify KDE, a guest frame, a whole boot or a
performance improvement.

The isolated Exoboot base is local commit
`fabeba0733fb14abf2f94f84e641f9dc2562c7a2`, tree
`8f389bd6fd774777afdcd5aad101cbd7fffdd320`, identical to the published tree at
`ee61f64a7200f7a6a7be2c512487e1da62c829a7`.

The source contract was coordinated against Skrillex candidate
`722b66b0ba7c14528c519c1f19290fd97ad850e4`. Its complete candidate tree is
`68c80f90dea9d33dd7471b3db8a4b3acb72760dc`; the eleven-path source/test-only
patch applied to native09's `c96942e46fef49eeeed87a64275fe843457df393` produces
`bd8afd84e1f35be86e66fc74745d6c4ee9393efa`. These are different tree identities.
The patch SHA256 is
`7edce13250c9a69061b314a38770f005fdd73f20b1fddc5490f0280717e4e4cd`.
Documentation-only source follow-ups do not change that source-only tree.

## Narrow integration

The existing builder accepts `--fixed-cache-diagnostics`, default false.
Enabling it requires both `--cpu-profile=experimental-amd64-v1` and
`--native-cache=dense-two-way`; an incompatible request fails before the output
directory is created. The dense geometry, original CPU gates, numeric libraries,
native platform sources and source-bundle identity rules remain in their
existing paths.

The new flags remain separate from the builder's shared `cpu_flags`,
`cache_flags` and `common` Make arguments. The final recipe receives exactly
`-DSKR_DIAGNOSTIC_FIXED_CACHE=1` through `REPLAY_CPU_FLAGS`, applying it in the
same compiler command to `source/x64_run.c`, `tools/linux/replay_system.c` and
`tools/linux/replay.c`, and every other C translation unit in that command.
These three files consume the changed result/statistics/execution ABI. The
separate network adapter retains its original POSIX feature scope.

The actual cache macros are `SKR_X64_FIXED_CACHE_2WAY` and
`SKR_X64_FIXED_CACHE_DENSE`; neither contains the word `NATIVE`. The validator
checks them against the builder's existing dense profile. Equivalent repeated
CPU/cache definitions are accepted because the real recipe supplies
`SKR_DIAGNOSTIC_TRACK_OS_XMM` twice. Undefinitions and conflicting definitions
are refused. The new ABI macro has one canonical definition; `=0` is refused
because the source uses `#ifdef`.

Without the option, the old statistics CLI test, compiler arguments and
qualification commands are retained. No diagnostics import, test binaries,
manifest feature or packaged helper is added. An extra read-only check refuses
an unexpected diagnostics macro, opaque input or missing expanded compiler
command instead of silently accepting a flag injected through Make settings.

## Required gates when enabled

| Gate | Contract |
| --- | --- |
| Numeric C control | Exact marker for **three newly added counter units**, aggregation, independent saturation and sticky overflow. This does not claim 28 independent numerical unit tests. |
| Fresh macro-off/on C controls | Full experimental CPU profile, dense flags, target Cortex-A57 flags, original reference/native parity cases, exact 4096/4112-byte boundaries, 74072-byte refusal, overflow retry/invocation refusals and regeneration. Both stdout and the native arena's sync-report stderr must be identical. |
| Final integrated ELF CLI | Six real synthetic runs: default progress, progress plus statistics, final-only statistics, seeded statistics, duplicate option and malformed option. The four old successful outputs remain exactly 3073 `Z` bytes plus `cI`; final progress retirement remains 15380 instructions and five calls. |
| Version 2 aggregate | Exactly 28 counters plus version/final/retired/calls/overflow, exact order, unique fields, canonical uint64 values, adjacent matching runtime snapshots, one final row at the end, monotonic aggregates and arithmetic partitions without overflow. |
| ABI/input audit | Real expanded compiler command and all three ABI sources, exact precompiled-object and library inventory, source/compiler/binary/input hashes, adapter compile options and explicit transitive header closure, symlink identity and raw command streams. Runs before any final-runtime CLI, and repeats after all new controls. |

The numeric/off/on compile-and-run pairs add six recorded commands. Six final
ELF CLI commands replace the one legacy CLI test on the enabled path. This is
twelve named additional records, or a net increase of eleven for an otherwise
identical invocation. It is not a claim that a future full build has completed
with any particular global command count.

The old statistics test cannot simply run unchanged on an enabled build: it
strips only ordinary `runtime-stats` rows before comparing stderr. The new gate
preserves every assertion used by that original builder invocation, then checks
the added rows explicitly. The original invocation did not supply the optional
clock-failure fixture; the builder's separate integrated host-clock gates are
retained.

## Counter interpretation

All 28 fields and version 2 are recorded in `fixed-cache-diagnostics.json` and,
for packaged builds, `MANIFEST.json` under `fixed_cache_diagnostics`. The feature
is `optional-fixed-cache-diagnostics-v2`; the bundle receipt also identifies
version 2. Output remains controlled by the existing runtime `--runtime-stats`
option.

The three dense additions have distinct meanings:

- `emitter_calls` counts every actual emitter invocation.
- `overflow_retries` counts a retry from the 4 KiB slot into the 64 KiB uncached
  area.
- `overflow_executions` counts entry into that generated uncached code, including
  entry followed by an IR fault. It does not count retirement or cache publication.

The audit requires `emitter_calls = emit_attempts + overflow_retries` and
`emit_attempts = emit_success + emit_failures`, together with lookup, miss-reason
and prefix partitions. Saturation makes arithmetic identities unsuitable for
performance interpretation; the qualified synthetic CLI therefore requires
overflow zero. Independent saturation is exercised by the numeric control.

## Provenance and audit boundary

The additional auditor requires the original source checkout, original build
output and dependency bytes. It refuses a record-only export with missing ELF,
library or source data. An operator can repeat it using:

```sh
python3 -B tools/p1/fixed_cache_diagnostics.py \
  --output-dir /absolute/new-build \
  --source /absolute/pinned-source \
  --commit EXACT_SOURCE_COMMIT --tree EXACT_SOURCE_TREE
```

SONAME operands retain their spelling, such as `libslirp.so.0`; resolved target
and symlink identity are separate seals. The linker whitelist parses complete
comma-separated options and cannot hide an additional archive after
`-Wl,-rpath-link`. The adapter whitelist allows the original DRM compatibility
forced include only for `nvgldemo_win_egldevice`; its bytes and resolved header
closure are sealed. ABI-consuming headers or types in those separate adapters
are refused.

This is **an additional diagnostic contract audit**, not a replacement for the
complete integrated artifact audit. External dependency origin, original
archive/library pins, package inventory and physical admission remain required
in the future complete qualification. The historical native07/native09 audits
and exact 136-command native09 export contract are not edited or relabeled.

## Verification performed here

`tests/fixed_cache_diagnostic_builder_gates.py` uses recorded Make/compiler/QEMU
stand-ins and a local temporary Git source fixture. It runs normally and under
`python -O`. Cases cover option restrictions, macro-off isolation, real repeated
CPU definitions, the source-mandated arena stderr, SONAME symlinks, exact
statistics/markers, missing or conflicting ABI sources and flags, hidden linker
inputs, extra forced headers, transitive ABI consumption, and changed
source/library/ELF/raw-record bytes.

The existing `tests/native_cache_builder_gates.py` and
`tests/native06_builder_gates.py` also run against this builder. These are
contract tests, not a new runtime build or device execution.

`source-arm-parser-receipt.json` independently applies the stricter marker and
aggregate parser to the already completed source gate's local AArch64/QEMU
records. It checks the raw statuses and stream hashes for numeric, dense-off,
dense-on, plain CLI and statistics CLI. The real aggregate has four snapshots,
15380 final retired instructions, five calls, 6154 lookups, 6143 prefix hits,
eleven misses and eleven emitter calls, with zero overflow. This receipt does
not qualify the integrated native runtime. Its parser-function hashes remain
explicit even if unrelated auditor code changes afterward.

## Publication and next qualification plan

1. Independent review accepted the source hashes in `independent-review.json`.
   Integrate this isolated Exoboot commit only after comparing the current
   target tree. No publication is performed by this work.
2. Keep [Skrillex PR1708](https://github.com/Garyu-tt/skrillex/pull/1708) as the
   donor/reference for the existing observer work; do not duplicate or alter
   that reservation. The coordinating operator's 19 December read-only check
   reported its head still at `18739fc8`, with no new dense reservation.
3. The operator chose to append the independently qualified dense follow-up to
   existing [Skrillex PR1717](https://github.com/Garyu-tt/skrillex/pull/1717),
   preserving donor attribution and prior evidence. “Frozen native09” refers
   to source `df4adc4b074d9fbe96ec29cff298e11bec175c58`, its exact tree and the
   artifact used by S35, not an immutable PR branch tip. Only the operator
   publishes; no force-push, merge, or change to PR1708 is part of this plan.
4. Pin the resulting source commit/tree and builder/helper revision before a
   later complete optional build. Qualify the additional records and the whole
   artifact with a new, explicitly versioned complete audit/export plan. Do not
   modify the old native09 evidence to make the new artifact fit it.
5. Only a complete audited new artifact can be considered for a separate
   physical trial. This implementation is not authorization or evidence for
   replacing the running native09 trial or skipping physical CPU admission.
