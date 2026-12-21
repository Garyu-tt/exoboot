# S35/native07: prepared launcher, predecessor still unresolved

This packet prepares the next RAM-only stock attempt from the existing S34
launcher at Exoboot commit `2af17454cc59812c869008c5ed52a6602bc18be2`.
It does not stage files, launch a guest or claim physical native07 qualification.
S34 remains owned by its existing coordinator; no process or remote file was
changed in this work.

The new paths are `/run/p0/p1-stock-amd64v1-s35-01` and its `sample-35`.
The launcher keeps the original kernel, expanded initrd and read-only S31
compressed disk in their accepted locations. It creates a new bounded COW
only after the same host/input/admission checks and sealed detached-child
checks used by S34.

## What changes

`tools/p1/launch_stock_compressed_s35.sh` derives from
`tools/p1/launch_stock_compressed_s34.sh`; `changes-from-s34.patch` records the
complete difference. The changes are the attempt namespace, native07 artifact
pins, exact S34 predecessor identity, unresolved-outcome admission guard and
corresponding diagnostic labels. Original S34 source and records are untouched.

The predecessor is exactly:

| Field | Pin |
|---|---|
| Sample | `/run/p0/p1-stock-amd64v1-s34-01/sample-34` |
| Runner PID | `31202` |
| Runner starttime | `8978916` |
| Start UTC | `2026-12-18T23:36:13Z` |
| Host boot ID | `6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6` |
| Raw status | `REQUIRES_OBSERVED_S34_RAW_STATUS` |
| End UTC | `REQUIRES_OBSERVED_S34_END_UTC` |

Both outcome placeholders are intentional. `prestage`, `launch` and the sealed
`_supervise` entry reject unresolved outcomes before any BusyBox call or file
mutation. Plan mode reports the unresolved predecessor. After pins are resolved,
admission still requires exact recorded boot/start/PID/status/end, a regular
completion record, the matching `S34_COMPLETE` line and absence of every
recorded runner, supervisor, memory-observer and launcher PID. A reused recorded
PID is conservatively refused.

Only the physical coordinator should replace the two outcome pins, after
observing natural closure and preserving the complete S34 archive and COW.
That preservation/offload is a separate coordinator operation; this launcher
neither performs nor claims it. Physical native07 CPU controls and fresh live
memory admission remain separate steps before a stock attempt. No termination
or synthetic terminal outcome is part of this packet.

## Exact runtime and unchanged guest contract

Pins come from the committed native07 artifact audit, SHA256
`5da93847b8d9b2f3dc622e0a612e5957e6fa2558c28b50834a34f47a0eea4fa4`.

| Artifact | SHA256 |
|---|---|
| Runtime | `ede41b244161d6a98899a4f50af86596c3e03d0306ac6cdead81f9be43ee4cf4` |
| Manifest | `22bfb00442b2c9f23e60c73e326b66405af2f45b60ee05815ad927e84acb03eb` |
| Checksums | `16d01bb3ef6c40025b6c9f2b18a955f9ca944b3e8215144ab448289639d71578` |

Page-rounded archive + extracted regular files + the existing 4 MiB work
allowance total **20,377,600 bytes**, within the retained 32 MiB transfer reserve.
The dense cache occupies **8,041,216 bytes** within the unchanged **8 MiB** backend
arena; no host-memory budget is reduced on that account.

The test compares the entire printed guest argv with S34 after only the new
runtime/COW path substitution. The guest command line, original input paths,
retired-instruction clock, host RTC/RNG options, 8-billion instruction limit,
1.1-million call limit, 4-hour wall bound, graphics and evdev arguments are
unchanged. Capture remains opt-in through `--capture-once`, with its existing
8 MiB reserve even when disabled; inherited capture environment is cleared.
There is no input injection or capture signal.

Guest RAM remains 1536 MiB, COW cap including metadata 128 MiB, backend 8 MiB,
startup/steady runtime 280/24 MiB and GPU shadow 256 MiB. Host reserve is 128 MiB
plus 8 MiB capture reserve, and another 32 MiB during prestage. No RSS or active
guest-memory credit is introduced.

## Focused offline verification

Command: `python3 -B tests/stock_s35_plan.py`.

**71 controls passed**, with empty stderr. `offline-controls.json` records the
launcher/test/audit hashes and individual cases:

- Exact committed native07 artifact and dense-arena accounting.
- POSIX shell syntax, full S34/S35 argv equivalence, capture on/off and refusal
  of unsupported options.
- Each separately unresolved status/end field, across prestage, launch and
  supervise modes with capture on/off: refusal before even the first stubbed
  BusyBox call and without creating the attempted target directory.
- Synthetic closed-S34 acceptance and refusal for mismatched boot/start/PID,
  missing/incorrect status/end/closure marker, linked records and each active
  or missing owner. Synthetic outcome values are confined to temporary fixtures.
- Actual memory-admission function at the unchanged pre/poststage boundary and
  1 KiB below it, with capture both disabled and enabled.

Only plan and unresolved-refusal modes ran as complete scripts. All record,
process and memory tests used isolated local fixtures. No resolved launch,
real mount, hardware read, network request, WSL staging or physical execution
was performed. `plan.stdout` and `plan.stderr` preserve the prepared command
and its explicit unresolved-predecessor diagnostic.
