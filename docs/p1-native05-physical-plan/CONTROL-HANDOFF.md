# Closed-S33 CPU control and exact native03 offload candidate

This records the original attempt01 candidate. Execution recovery now uses the
fresh directory02 and verified self-renice described in `CONTROL-02-HANDOFF.md`.
The original target directory, refusal logs and once-only guard remain immutable.

This is an offline future control. Nothing here was deployed, deleted or run on
the Switch, and the reciprocal binary was not executed again. Native03, native04,
native05 and the running S33 source/package remain immutable.

## Root invocation contract

`tools/p1/native05_cpu_control.sh` has three separately invoked modes:

- `plan` reads no target state and changes nothing.
- `offload` verifies and removes only the exact backed S32 `runtime` directory
  and `runtime-addon.tar.gz`. It never calls `run`, stops a process, unmounts a
  filesystem or changes USB. S32's initrd, sample, logs and COW are excluded.
- `run` requires the original S33 runner to be absent, complete raw/end records,
  unchanged predecessor identity and no known Linux guest runner. It never
  calls `offload` or stops S33. If S33 is still active it refuses.

The root coordinator must first verify the committed backup audit, preserve its
laptop originals, and serialize operations on these root-owned paths. The
script cannot read the laptop backup from the Switch. The accepted backup is
`p0/p1-native03-backup-bbd0941-01/native03-integrated-runtime-arm64-addon.tar.gz`,
6,553,039 bytes, SHA256
`6b7e741a63a2bfa91b647a97516f668cbd575e9bc411f9dc28f468ca4714620e`.

Stage only the reviewed script and, when needed, the exact static reciprocal
binary in a newly created root-owned mode0700 directory:
`/run/p0/p1-native05-cpu-control-01`. The binary's expected name is
`x64-sse-approx`; its 1,130,608-byte size and SHA256
`ea5758523a8c942fd31b82abb18785b2baa715347fc1cfb1ceee85f81b16a9bc`
are checked before and after a run. Invoke each selected mode through the
existing `/p0/busybox sh`, with owner-retained stdout/stderr. Do not stage or
invoke anything automatically from this handoff.

All mutation modes require the pinned AArch64 boot, 4 KiB pages and a private
RAM directory. Each creates a fresh attempt record and an atomic once-only
directory immediately before mutation/execution. Partial failures leave all
records and the once-only guard intact. Do not remove that guard to retry;
review the recorded state first.

## Offload checks and limits

The embedded inventory binds exactly **24 regular files and four internal
symlinks** to the durable backup. It verifies archive size/hash/observed blocks,
all regular hashes/sizes, owner/root-only write permissions, link counts, exact
directory membership and exact internal link targets. Additional/missing files,
external links, unexpected hardlinks or group/world-writable objects refuse.

Before deletion it scans every observed process's maps, cwd, exe, root and open
descriptors. Both displayed paths and device/inode identities are checked, so a
different displayed alias cannot evade the reference check. Inaccessible live
userspace records refuse; a vanished process is allowed. An unreadable kernel
thread/zombie cwd/exe is excused only after successful reads prove both maps and
argv empty; an unreadable descriptor is never excused. File hashes are checked
again after scanning, and before/final file identities must match. Removal uses
only the exact sealed member names and known empty directories, with no recursive
removal or wildcard.

These are point-in-time checks under the coordinator's exclusive path ownership.
They cannot prohibit an independent root actor from opening a path immediately
after the scan. Do not run a competing build, guest launch, restoration or access
to the old paths while offloading. The operation retains before/after meminfo,
mounts, UTC, block identities, `du`, removed names, predecessor state and the final
absence record. **No theoretical page allocation becomes memory credit.** Actual
free memory must be sampled again for later work.

## CPU admission and outcome

The active-guest RssAnon-credit proposal is intentionally absent. The run mode
requires S33 to have completed normally or failed with its own recorded outcome;
it does not guess or manufacture that outcome. It binds PID 20200, start 8209942,
boot `6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6`, and the native04 runtime hash
`81d08ef45a43aba9d2c20e71626cb4060091c4a6a5186d9759ac7615e1a3a25d`
before and after the control. Reused PID or changed boot/runtime refuses.

The admission formula is `MemFree - CmaFree >= 128 MiB + 40 MiB`, with zero
swap. The unchanged host reserve is 128 MiB and the additional control envelope
is 40 MiB. No anonymous/file/shared/cache/COW memory is credited. Fresh admission
does not depend on how much the old archive was expected to free.

Limits are AS 32 MiB, stack 1 MiB, CPU 30 s, wall 60 s with 2 s TERM-to-KILL grace,
zero core and nice+19. An unsupported limit refuses. Capture/loader/QEMU logging
environment variables are cleared. The watchdog applies only to this child.
CPU execution must return zero, leave stderr empty and emit exactly once:

`Legacy RCP/RSQRT: hardware=0 API=59160 guest=23664 faults=72 PASS`

The recorded result must also identify physical execution provenance.
`hardware=0` excludes the x86 oracle on ARM; it does not mean an emulated ARM
host. The control does not qualify Linux/KDE, graphics, full-runtime fixed cache,
frame presentation or performance. Caps are proposed enforced bounds, not
measured physical peak RSS or timing.

## Offline verification

`tests/native05_cpu_control_plan.py` exercises the actual read-only functions on
synthetic fixtures: exact/one-KiB-below memory thresholds, malformed and duplicate
fields, no anonymous credit, predecessor identity/completion, mapped path and
inode aliases, descriptor/cwd references, unreadable proc records and known guest
quiescence. It also binds the embedded inventory to the durable backup audit.
It only executes complete-script `plan`; no destructive mode or CPU binary is
executed. The source/test hashes and individual results are in
`control-offline-tests.json`. Real proc/mount/ownership and physical mutation are
not qualified by these offline controls.

The 43 offline controls pass. Independent read-only review by handoff_audit
found no concrete safety/accounting blocker, including the final source SHA
`ac30ea1f3d982ee104f754791559cfe04448cea5dffe729ba8d6f2089d1a73ff`.
The reviewer independently matched the full inventory to the backup audit and
confirmed the zero-credit closed-S33 guard. No tests or hardware operations
were repeated by the reviewer; exclusive root coordination remains a prerequisite.
