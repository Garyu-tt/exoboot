# Offline check of completed VirtIO GPU submissions

This tool reads a sealed local archive. Exit 0 means the supplied records support a positive delta in completed, nonempty guest SUBMIT_3D requests between two live runtime samples. The host metadata separately reports the specified nonsoftware VirGL configuration and NVIDIA Tegra X1 GL renderer. A stream may contain state changes alone. The result gives no application, draw, displayed frame, panel observation, processor execution or physical source authentication.

The positive tests are synthetic and remain in memory. The historical S31 control supplies 806 genuine progress/runtime pairs and a matching host renderer. It contains no GPU submit telemetry and is rejected as submission evidence. The Native11 and Native12 release binary digests are both excluded. G03 and G04 cannot gain this measurement retrospectively.

## Usage

```sh
python3 -B -m unittest -v
python3 -B check_submits.py "$ARCHIVE" --interval-sha256 "$INTERVAL_PIN" --binary-sha256 "$BINARY_PIN"
python3 -B check_submits.py "$ARCHIVE" --interval-sha256 "$INTERVAL_PIN" --binary-sha256 "$BINARY_PIN" --plasma-receipt-sha256 "$PROBE_PIN"
```

All inputs are local regular files. The checker only opens them for reading. A missing, unsupported or inconsistent record fails with exit 1 and no report. Obtain the interval and optional probe hashes independently of the files being reviewed. Supply the separately audited binary digest for the future build that enabled both fixed-cache v2 and GPU submissions v1. The checker compares this digest against owner records. Verification of the binary itself, source, compile flags, loader and provenance is a separate task.

The [test results](results.txt) used Skrillex 791d3d21cd99de25f4fb9995d5a83ad200087abb and Exoboot b43aeaa4840fd64ff60c72cf7f8757117f83c59c. The schema check skips if a sibling skrillex checkout is absent. The S31 archive check reads this repository. The analyzer itself is standalone.

## Future archive contract

The startup parser also covers one or two original evdev devices as
in the historical S35 layout. It checks matching argument paths, metadata,
MMIO addresses and IRQ records in order. It reads no devices. Names and
serial data are never included in the report. Keep raw logs private.

Preserve these files with their exact bytes. The two LIVE acquisitions and the receipt need independent observation on the same host CLOCK_MONOTONIC time base. Presence of an owner label in an unsigned archive cannot authenticate its origin.

| File | Input |
| --- | --- |
| `runner.log` | Full contiguous runner stderr from byte 0 through the right LIVE prefix, up to 64 MiB. Keep LF terminators, the boot sequence, startup GPU identity, every progress group and auxiliary record. A filtered frame log omits required rows. |
| `argv.nul` | Original NUL-delimited loader and runner arguments including the final NUL, up to 16 KiB, compared byte for byte with the live command line at acquisition. |
| `interval.json` | Independently pinned receipt in the exact schema below, up to 16 KiB. No duplicate keys. |
| `receipt.json` | Optional unmodified p1-plasma-probe-v1 receipt up to 8 KiB. Use the same external pin as the separate Wayland session checker. |

`interval.json` has the following exact keys.

| Record | Fields and meaning |
| --- | --- |
| Top level | `schema` equals `p1-submit-interval-v1`, plus `identity`, `left`, `right`, `runtime_fixed_sha256`. |
| identity | `host_boot_id` and `guest_boot_id` are distinct lowercase UUIDs. `host_pid`, `host_start_ticks`, `runner_dev`, `runner_ino` are positive integers for the runner and the original runner log device/inode. `start_utc` uses YYYY-MM-DDTHH:MM:SSZ. `binary_sha256` and `argv_nul_sha256` are lowercase hex. |
| left, right | Each contains `prefix_bytes`, `prefix_sha256`, `before`, `after`. The byte count and hash cover the entire observed prefix of the same original file. The last complete statistics group in each prefix selects the pair. |
| before, after | Each contains the independently checked `identity` object, `state` equal to LIVE, `proc_state` equal to R or S, `raw_status` and `end_utc` both null, `monotonic_ns` and `runner_bytes` as positive integers. Timestamp before obtaining the initial file length and after obtaining the final length. Require before length ≤ archived length ≤ after length, without intervening truncation. |

The expected `runtime_fixed_sha256` hashes the exact concatenation in file order of all `runtime-stats ` and `fixed-cache-stats ` lines through the right prefix, including each LF. Retain the digest directly from the independent acquisition. It checks byte preservation against that source. It cannot establish that two different runner builds would have produced identical observations.

The supported launch profile uses Linux Direct16, native mode, 1536 MiB, the graphics budget, explicit progress and call ceilings, runtime statistics, original compressed kernel and disk, RTC, host seed, borrowed EGL display, GL, a 1280×720 guest and a 720×1280 rotated presenter. The EGL/GL version values match the archived Tegra X1 profile. Unrecognized formats, devices, software modes, repeated GPU attachment, errors, close or stop records fail closed. No renderer is instantiated.

## Why these checks matter

The replay loop emits adjacent progress, runtime, fixed-cache v2 and GPU submit v1 rows. Their join keys must match exactly. Every group from boot must be present. With slice size 8192 the next retired delta is at least the requested progress step and at most that step plus 8191. Requiring a step of at least 8192 makes even one omitted full group distinguishable. This checks missing progress groups in an otherwise authentic stream. It cannot detect arbitrary rewriting of an entire archive or independently prove completeness of unrelated diagnostics.

The code checks monotonic counters and arithmetic partitions on every difference, including the first group relative to zero. A reset during negotiation before the left sample is allowed. All reset deltas thereafter must vanish. Fixed-cache, runtime and submit overflow flags, failed accounting, a non-live final row and lack of an actual nonempty delta each cause refusal. For n new nonempty submissions the byte delta must be a multiple of four between 4n and (1048576 − 32)n. These bounds use the default device command limit and the 32-byte request header.

The paired report spans the actual sample boundaries. A prefix acquisition may be later than its last sample. The optional probe join therefore performs a separate, conservative time check. Let e[j] be the runner elapsed nanoseconds at sample j, a the left sample index and b the right one. The unknown start time O of the runner statistics clock obeys

```text
max(0, left.before.monotonic_ns - e[a+2]) <= O
O <= min(left.after.monotonic_ns - e[a], right.after.monotonic_ns - e[b])
```

The runner uses serialized, unbuffered stderr statistics callbacks. The first new group may have been in flight during acquisition. The second new group must follow that acquisition's initial length observation. This reasoning requires an append-only, unbuffered runner log and the same host monotonic clock. Forwarded or delayed log streams are unsupported. Both endpoints of the inner pair must fall strictly inside the probe's recorded time bounds for every admissible O. At least two such samples and a positive inner delta are mandatory. A short probe may supply insufficient evidence.

The optional join validates the probe receipt's host and guest boot identity, host PID, start ticks, timing and serial metadata fields. It does not examine a serial transcript. Independently validate the exact same receipt and transcript with Exoboot's `p1-plasma-session-20261220/check_session.py future`. Even a passing Wayland report and a positive inner delta cannot identify which process submitted a command.

## Optional backing row

For a separately reviewed build with both GPU diagnostics enabled, append
`--gpu-backing-v1` once to either archive check. This mode requires a fifth
LF-terminated row immediately after every GPU submit line, including groups
before the left boundary. Without the switch, the original four-row parser
rejects any extra backing row. Missing, duplicated, reordered, mixed and
partial groups fail. Preserve the full bytes including the fifth row in
both prefix hashes. The runtime/fixed-cache hash still covers only its
original two lines. Keep the invocation with the evidence since both modes
use the original receipt and result schemas. The Python entry points
`archive` and `inspect` accept the keyword-only argument `backing=True`.

The extra check targets the AArch64 layout and default quotas in Skrillex
00040174874aad1ab498ceecae36cd39c9ca7570. It joins final, retired, calls and
resets with the same sample, checks the attempt partition and rejection
history, and rejects overflow, quarantine and recorded backend failures.
Only lifetime maxima and counters must be monotonic. Live allocations can
fall after release. Peak SG and peak shadow can occur at different times.
The requested peak can exceed actual allocation after an allocator failure,
and a rejected request can exceed the normal quota. The optional check
permits consistent non-backend refusals, so success makes no claim that
every attachment succeeded or that sufficient physical RAM was available.
Attachment completions never count as completed SUBMIT_3D commands.

### Aggregate SG quota

The separate `--gpu-backing-v2` mode (Python `backing_v2=True`) requires
version 2 in every fifth row and an exact `sg-limit-bytes=33554432`.
Use only one backing switch. The submit row remains version 1. This mode
checks the additional rejection bucket, peak bounds and SG refusal history.
A rejected SG list can increase the declared size without creating an
allocation request. Its size must fit the wire command and entry count.
The cap includes the pending SG array. Exactly reaching the cap is possible
without a refusal.

A consistent nonzero cumulative `reject-sg-limit` anywhere in the archive
returns exit 1, an explicit diagnostic on stderr and no positive report.
The Python API raises `SgLimitRefused`. An inconsistent record or overflow
also fails closed. Accepted reports retain the existing schema, scope and
limitations. No outcome grants physical memory or guest compatibility
approval. The 96-byte control maximum lower bound still applies after a
successful submit because its context required a valid CTX_CREATE.

## Source correspondence

- Skrillex `tools/linux/replay.c`, `replay_system.c`, `replay_budget.h` and `replay_gpu.c` define ordering, limits, elapsed-time source, startup and failure records.
- Skrillex `source/virtio_gpu.c` increments submit totals only after successful backend completion. `tools/virgl/egl_device.c` emits the distinct host GL identity.
- Exoboot `tools/p1/fixed_cache_diagnostics.py` defines the v2 counter partitions. Its build-time final-row checks are separate from these live-prefix checks.
