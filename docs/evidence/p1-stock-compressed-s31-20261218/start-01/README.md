# Physical S31 start: unchanged Ubuntu with compressed host storage

**The stock guest started at device UTC 15:49:57 on 18 December 2026.** This
packet establishes the actual launch and early execution. Its immutable
device snapshot spans 15:53:16–15:53:44 UTC; the runner was in state R with
the same process identity. It is not a final guest result or KDE acceptance.

The 40,138-byte archive has SHA256
`7c7edc7395f1a945277bfcf9082d7c895e01ad6aa1ebd5839e76f42a04ed962f`.
Its device-printed digest, laptop receiver receipt and local bytes agree.
The laptop received it at 15:57:30.765538 UTC. Device timestamps, receiver
timestamps and runtime elapsed counters are kept distinct; no mixed-clock
duration is inferred.

## Launch identity and configuration

| Record | Verified value |
| --- | --- |
| Host boot | `6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6` |
| Sample | `/run/p0/p1-proshka-s31-01/sample-31` |
| Supervisor | PID 14097, session/group 14097, no controlling TTY, stdin `/dev/null` |
| Runner | PID 14550, start time 6181371, parent/session/group 14097 |
| Launcher SHA256 | `a384454b7d1da2406e05117ebdeb02a113f14e12bdaa13c1036c5317df121420` |
| Skrillex source | `f393c2468a791dbaf3c8d740eebcc2539623e246`, tree `a3a37993b2203f63f440b75341591e6fed73adf5` |
| Runtime manifest SHA256 | `e57614660f7a26f4e74c00a8002a6e10abd5d6c2bac56724497bdf401a48d6cb` |

Target BusyBox syntax/plan and the launch request returned raw 0. The archived
launcher matches the reviewed source. The 27 NUL-delimited arguments exactly
match both the captured runner cmdline and the independently reviewed plan.
Initial process identity was recorded before BusyBox exec'd the ARM64 loader;
PID and start time remain identical in the live snapshot. The saved mappings
include the expected new runtime executable.

The command uses the original Ubuntu 6.8.0-151 kernel and initrd, 1536 MiB RAM,
normal `graphical.target`, native translation, host RNG with sensitive
diagnostics omitted, runtime statistics and opt-in executable fingerprints.
Its bounds are eight billion retired instructions, 1.1 million calls and
7200 seconds with a five-second TERM grace. The serial FIFO is retained for
the coordinator; the launcher sends no guest input. No attempt is stopped
automatically at an intermediate shell.

The runtime reports the original kernel SHA256 and ordinary virtio-block
over the verified 682,305,938-byte compressed base. The logical disk remains
3,221,225,472 bytes with original digest
`32cf6249beec88a14072c836c8da97bfd145e6f7ecbd71a21310e3988010b202`.
Backend startup reports 3,050,576 bytes of metadata workspace, separately
reserved by the memory policy. Host compression does not modify guest bytes.

## Actual final memory gate and COW ordering

The saved target poststage gate returned raw 0, `fits`. Replaying the exact
saved meminfo through the same reviewed gate reproduces every JSON field.

| Budget item | Bytes |
| --- | ---: |
| MemFree before new COW | 2,842,853,376 |
| All free CMA preserved | 527,433,728 |
| General free memory | 2,315,419,648 |
| Peak additional requirements | 2,306,867,200 |
| Remaining beyond all explicit reserves | **8,552,448** |

The peak includes the full guest, full 256-MiB COW cap including metadata,
backend heap, host reserve and the larger of startup/steady runtime and GPU
allowances. The already resident base receives exactly 682,307,584 bytes of
credit; no Cached or MemAvailable credit is used. This is a capacity policy,
not an empirical bound for every NVIDIA allocation.

Final admission's mounts contain the read-only 704-MiB base tmpfs and no COW
mount. The subsequent start mounts add the new private 256-MiB tmpfs with
`nosuid,nodev,noexec`. The observed COW logical file size is 268,382,208 bytes,
within the full-file cap; only 204,800 bytes were allocated at this early
sample. The policy still reserves the entire cap, not just those blocks.

## Bounded early-execution evidence

The snapshot records exact copied lengths: runner log 106,530 bytes, serial
log 8,865 bytes and memory samples 558 bytes. None is a final log. There are
44 monotonic progress/statistics pairs. The last printed count is
**176,239,246 retired instructions / 21,518 calls**, at runtime elapsed
214,470,802,522 ns. All captured statistics have `final=0` and
`accounting-fault=0`. Native synchronization counts are a different metric
and must not be reported as retired guest instructions.

The eight memory samples preserve the same PID/start time. Their minimum
MemFree is 2,628,268 KiB, all report CmaFree 515,072 KiB, and the maximum
reported VmHWM is 221,536 KiB. These sparse early samples do not establish
the run's eventual memory peak. The guest serial prefix reaches the original
kernel's FXSAVE selection; it contains no desktop result. No final stop or
native presenter frame appears in this runner prefix.

The separate mini-preflight's cleanup blank frame remains a different test.
This start packet establishes neither guest rendering nor KDE. The running
runtime retains its original presenter; later frame-category diagnostics
are developed in a separate branch and were not applied to this process.

## Export failure preserved

The first export directory, `start-export-01`, remains separate. BusyBox
`tar -z` tried to execute external `gzip`, failed command lookup and left a
zero-byte archive. The saved serial prefix includes both the actual error
and the zero-length listing. That archive is not used as evidence payload.

The coordinator created `start-export-02` using explicit BusyBox `tar` and
`gzip` applets. Its archive returned raw 0 and is the verified payload here.
These commands copied immutable records and bounded live-log prefixes; they
did not replace the guest, write its FIFO or change its launch configuration.

## Durable files and independent checks

The archive was inspected before extraction. It contains 35 regular files;
absolute paths, traversal, links and special files were refused. Every
extracted file is size/hash checked and matches the archived bytes.
[archive-members.json](archive-members.json) records those identities.

The packet also preserves a 38,172-byte serial11 prefix and sent-once command
receipts 0018–0026. Its first 28,541 bytes exactly match the earlier preflight
snapshot. The prefix ends after the successful archive creation; command0026
has a sent receipt, while receiver metadata independently proves delivery.
The active capture continued beyond this immutable prefix.

[verify_saved_evidence.py](verify_saved_evidence.py) validates 21 exported
artifact identities, all 35 archive members, nine command hashes, source and
process identity, exact argv, memory accounting and prefix boundaries.
[verification.json](verification.json) is its result. The preserved
[reviewed-gate.awk](reviewed-gate.awk) is copied from the repository at the
exact SHA pinned by the physical launcher; it is not misrepresented as a
separate device export. Verification only reads these saved files and
replays the saved memory input. It never contacts hardware or infers current
process liveness from old PIDs.
