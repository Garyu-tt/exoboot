# S35/native09: prepared launcher with unresolved artifact pins

This change prepares `tools/p1/launch_stock_compressed_s35.sh` for the native09
build. It does not stage files, launch a guest, mount anything, use a network
service or qualify physical execution. The previous native07 planning packet
is historical and remains unchanged.

## Admission and identity

The physical coordinator supplied the observed S34 closure below. This offline
work pins that observation and tests fixture records; it does not independently
reobserve the host.

| Field | Required value |
|---|---|
| Sample | `/run/p0/p1-stock-amd64v1-s34-01/sample-34` |
| Host boot ID | `6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6` |
| Runner PID / starttime | `31202` / `8978916` |
| Start UTC | `2026-12-18T23:36:13Z` |
| Raw status | `3` |
| End UTC | `2026-12-19T02:08:47Z` |

Admission now compares `completion.json` byte-for-byte with the S34 writer's
canonical record, including its final newline: schema `p1-s34-completion-v1`,
`runner_raw_status:3`, `guest_acceptance_claimed:false`, `kde_claimed:false`,
and frame evidence `raw native-presenter producer/consumer lines in runner.log`.
The exact completion marker and all prior boot/start/PID/outcome checks remain.
All four owner record files remain mandatory; their recorded runner, supervisor,
memory-observer and launcher PIDs must be absent from `/proc`.

Seven native09 fields deliberately remain `REQUIRED_NATIVE09_*` placeholders:
`SOURCE`, `SOURCE_TREE`, `RUNTIME_SHA`, `MANIFEST_SHA`, `SUMS_SHA`, `PACKAGE_SHA`
and `TRANSFER_ALLOCATION_BYTES`. Each unresolved field prevents admission.
`prestage`, `launch` and `_supervise` refuse before their first external command
or file mutation. Plan mode reports the unresolved native09 build and resolved
S34 outcome.

The coordinator must fill those seven fields from the audited native09 build
and its memory accounting. The retained package is expected at
`/run/p0/p1-stock-amd64v1-s35-01/integrated-runtime-arm64-addon.tar.gz`.
Launch and detached-child input checks verify its checksum and require the
sealed manifest's `skrillex_commit` and `skrillex_tree` to match the source pins.
The source/tree/package identity is printed by plan mode and recorded in the
new sample's `build-contract`. Physical CPU controls, fresh host checks and
memory admission remain coordinator operations before launch.

## Preserved execution contract

The entire printed guest argv matches S34 with only the S35 runtime/COW paths
substituted. Original Ubuntu kernel, expanded initrd and read-only compressed
base locations, retired-instruction clock, native presenter, display/input
arguments, 8-billion retired limit, 1.1-million call limit and four-hour wall
bound are unchanged.

Budgets remain 1536 MiB guest RAM, 128 MiB COW including metadata, 8 MiB backend,
280/24 MiB startup/steady runtime, 256 MiB GPU shadow, 128 MiB host reserve,
8 MiB capture reserve in both capture modes, and 32 MiB extra prestage reserve.
The runtime package plus page-rounded extracted regular files and existing
4 MiB work allowance must fit that transfer reserve.

S35 contains no `nice` invocation, so the unavailable BusyBox `nice` applet is
not a launcher dependency. Its existing priority behavior is unchanged.
The inherited memory observer remains bounded to 242 samples at 30-second
intervals (about 121 minutes), shorter than the four-hour guest bound; independent
start/end snapshots still run.

## Focused offline verification

`python3 -B tests/stock_s35_plan.py` passed **85 controls** with empty stderr.
The suite checks POSIX shell syntax, exact S34/S35 argv equivalence, capture
configuration, individually unresolved native09 fields, zero BusyBox calls and
no target directory creation for unresolved modes, predecessor identity and
owner fixtures, exact/missing/contradictory completion records, and unchanged
memory-admission boundaries and one-KiB-below refusals.

Only plan and unresolved-refusal modes ran as full launcher scripts. All other
record, process and memory checks used isolated local fixtures. No resolved
launch, real mount or physical host qualification ran. `git diff --check` passed.
