# Physical S31 input staging and first target memory gate

This is an immutable snapshot of the first **15,927 bytes** of active WSL
serial capture11, exported at 2026-12-18 15:36:41.201 UTC. The live capture
continued afterward. The snapshot is SHA256
`901973b2e78771624e4714413324f3070ac296278526e31ecda1d201877d902f`.
It also preserves commands0001–0012 and their original sent-once receipts,
plus the pinned input server's plan, ready/launch records and request/transfer
logs. The reviewer performed saved-file reads only, with no USB, COM, guest
launch or network operation.

All 30 exported files match `artifact-hashes.json`; all 12 command byte counts
and hashes match their sent receipts. `verification.json` records the resulting
checks. The prefix contains a real response from original host boot
`6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6` and the operator's following physical
commands/results. Their printed raw statuses are distinct from the file-read
tool's own successful status.

## Accepted staging observations

| Input / property | Observed result |
| --- | --- |
| Memory gate | Exact `c297e59a...` helper delivered, SHA checked; BusyBox prestage raw 0. |
| Original kernel | Existing S30 kernel reused; 15,128,968 bytes, SHA256 `fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be`. |
| Compressed base | 682,305,938 bytes; SHA256 `91d4da61021610118583bac9bd1509312ca8f84ee63f12e548abfc27f8467d5f`; receiver verify raw 0. |
| Original initrd | 19,657,493 bytes; SHA256 `6877e6f862d7812c061b192add26ac849f6bd8ed00d15eececda9ba590d35863`; receiver verify raw 0. |
| Previous runtime addon | 4,374,137 bytes; SHA256 `04701500a199ebd7a7f7ff798f54b968b1b6bde1bc69fc87b1905cda5d19e465`; receiver verify raw 0. This is source 0b1b6496, not the later RDSSP build. |
| Base filesystem | Separate tmpfs at `/run/p0/p1-proshka-s31-01/base`, size 704 MiB, `ro,nosuid,nodev,noexec`, mode0700. |
| Base identity | UID0, mode0444, device19/inode37783, one link, 1,332,632 allocated 512-byte blocks. |
| Actual base residency | 682,307,584 bytes, equal to the full file rounded to 4096-byte host pages. Auxv directly reports `AT_PAGESZ=4096`. |

The containing `/run/p0/p1-proshka-s31-01` remains ramfs; the base is explicitly
in its separately mounted tmpfs. The report does not apply sparse-file/block
accounting from tmpfs to arbitrary ramfs files.

## Actual BusyBox admission

`prestage-gate.json` is the complete JSON parsed from the serial response.
The target ran BusyBox 1.37.0 with the reviewed gate, phase `prestage`, no
resident-base credit, 1536-MiB guest, 256-MiB whole COW cap, 8-MiB backend,
252,474,029 startup-runtime bytes, 16-MiB steady-runtime allowance and 256-MiB
GPU backing shadows. Host reserve was 168 MiB, including 40 MiB for the staged
initrd/addon/unpacked runtime; the kernel was reused.

MemFree was 3,562,938,368 bytes and all 527,433,728 bytes of free CMA were
preserved. The peak additional reservation was 3,031,117,824 bytes, leaving
**4,386,816 bytes**. Cached/MemAvailable credit was zero. This demonstrates
the target awk calculation and one necessary capacity condition. It does not
run the full 26-case host suite on BusyBox, prove a native GPU allocation bound,
or replace fresh poststage admission after the final runtime is present.

## Transfer timing and provenance

The pinned sender plan allows only the intended USB peer and explicit file
names under nonce `cd1b9050602647b2b23e698555b7ce48`, port26321. Its raw transfer
records contain complete byte counts and expected digests; the serial receiver
records independently confirm the SHA checks and raw 0 before final filenames
and base read-only remount.

The base transfer's device UTC start/end are **15:23:35 / 15:23:58**. The
server separately measured **23.144307636 seconds** using its monotonic clock.
No device/server wall-clock subtraction is used. This is one artifact delivery,
not an assertion of sustained network throughput or guest execution speed.
The initrd and previous addon have their own preserved sender/receiver records.

## Remaining work at this snapshot

The original inputs and previous runtime archive are staged. There is no S31
guest launch or final poststage admission in this prefix. The source
`f393c2468a791dbaf3c8d740eebcc2539623e246` RDSSP runtime is built separately
in laptop staging v3; its final package and exact launcher pins need their own
qualification/transfer records. The old package is retained.

Only the coordinator operates the active console or launches the guest.
Future acceptance needs a fresh poststage calculation, exact frozen launcher
and binary, owned COW, bounded detached execution and actual guest milestones.
S27, slot A, common IPL, SD and original distribution bytes remain preserved.
