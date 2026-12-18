# S31 memory admission for compressed base plus bounded COW

`native-memory-admission.awk` is a read-only capacity predicate. It runs with
the existing BusyBox `awk`, reads a fresh `/proc/meminfo` once, and prints a
JSON calculation. Exit 0 means the supplied reservations fit; 3 refuses for
insufficient memory; 2 rejects malformed or unsupported inputs. It does not
copy a file, allocate guest RAM, configure a network or launch a guest.

## Decision from the reported physical snapshot

The operator reported `MemFree=3481124 KiB`, `MemAvailable=3891120 KiB`,
`CmaFree=515072 KiB` and no swap. These are historical observations, not a
substitute for a new check immediately before transfer and launch. The
reconstructed offline fixture is labelled as such; its `Cached` value is
synthetic and deliberately irrelevant.

The prepared immutable compressed artifact is 682305938 bytes, SHA256
`91d4da61021610118583bac9bd1509312ca8f84ee63f12e548abfc27f8467d5f`.
Its original 3 GiB disk is unchanged, SHA256
`32cf6249beec88a14072c836c8da97bfd145e6f7ecbd71a21310e3988010b202`.
The backend author reports a full 256 MiB COW cap **including file metadata**,
and an 8 MiB reservation for its heap index/maps, decoder and scratch buffers.
These are component inputs from that separate development lane, not proof
that its backend or physical delivery has passed final qualification.

| Account | Bytes / MiB |
|---|---:|
| Reported free memory | 3564670976 / 3399.53515625 |
| Entire free CMA excluded from general allocation budget | 527433728 / 503 |
| General free memory | 3037237248 / 2896.53515625 |
| Compressed base, rounded to the accepted 4 KiB host pages | 682307584 / 650.69921875 |
| Unchanged profile16 guest | 1536 MiB |
| Full COW file cap, including metadata | 256 MiB |
| Remaining before other reservations | 453.8359375 MiB |

The old sparse RAW plan needed about 1793.1875 MiB merely for its initial
allocated data. With 1536 MiB guest RAM and all free CMA preserved, that already
exceeded the historical general budget by 432.65234375 MiB before runtime,
filesystem growth or graphics. A 1024 MiB guest would leave only 79.34765625 MiB
at that incomplete stage. Moreover, current LD16 ABI and layout validation
require `SKR_LINUX_DIRECT16_INSTALLER_BYTES=0x60000000` (1536 MiB); its current
CLI supports 1536/3072. A two-bank CLI change alone cannot make 1024 supported.
The compressed design retains the existing guest RAM and guest disk bytes.

## Startup and steady allocations

Source inspection shows these original stock input buffers are retained until
the old runner's final cleanup:

| Input copy | Bytes |
|---|---:|
| Original bzImage | 15128968 |
| Original initrd | 19657493 |
| Native decoded ELF, from the actual stock runner log | 66692624 |
| Total | 101479085 |

Profile16 additionally uses 38 MiB of temporary staging: 2 MiB runtime area,
16 MiB rounded kernel and 20 MiB rounded initrd. That staging is unmapped before
the GPU is initialized or the guest executes. The native kernel decoder is
closed before profile16 staging is allocated. Do not sum those two transient
phases as if they necessarily coexisted.

The proposed explicit policy below reserves the larger of 38 MiB staging and
a conservative 128 MiB native-kernel-decoder startup allowance, plus the
101479085-byte input copies and 16 MiB for core execution state/JIT. The 16 MiB
core and 128 MiB host reserves are **policy allowances**, not measured bounds
for every library/driver allocation. The fixed executable arena accounts for
8 MiB within the core allowance; do not add it a second time.

During guest execution, VirtIO GPU can separately allocate host backing
shadows up to its configured 256 MiB total. That is additional to the guest's
own RAM. The GPU resource-byte estimate/driver allocations are not equivalent
to this CPU shadow. Free CMA is kept separate for native NVIDIA use; this
predicate does not prove that the renderer's allocations fit or can obtain
contiguous memory. Record actual RSS/CMA behavior during a bounded trial.

With backend 8 MiB, GPU shadows 256 MiB, host reserve 128 MiB and core reserve
16 MiB, the current lifetime of the input copies leaves **-53416621 bytes**
(about -50.94 MiB) at the steady peak: refuse this policy on the old snapshot.

A small host-only lifetime change has been handed to the compressed-runtime
author and independent reviewer: after guest installation, RNG setup and
construction of `ReplayConfig.entry`, release `kernel`, `initrd` and the native
ELF owner before guest execution, retaining correct cleanup ownership. If
that source change is implemented and qualified, the same explicit policy
would leave **48062464 bytes** (about 45.84 MiB). This is a planning result,
not evidence that the old runner already releases the copies or that KDE fits
all GPU/host allocations. Do not select the reduced steady input until the
actual launch binary carries the qualified fix.

The predicate evaluates:

```
general_free = MemFree - CmaFree
future_base = page_round(base_bytes) - already_resident_base
fixed = guest + future_base + full_COW_cap + backend + host_reserve
startup = fixed + startup_runtime
steady = fixed + steady_runtime + GPU_host_shadows
remaining = general_free - max(startup, steady)
```

It reserves full guest capacity despite lazy `MAP_NORESERVE` mappings. It never
credits `MemAvailable` or `Cached`: ramfs has no backing store to evict those
file contents to. No swap is required for this residency accounting; a host
with swap enabled is refused instead of treating allocated tmpfs blocks as
necessarily resident.

## Invocation and staging accounting

All sizes below are explicit policy/source inputs. Use only a quiescent host,
the actual qualified runtime/backend, and a single immutable RAM base copy.
Extra transfer archives, encoded payload copies or other allocations need
their own reservation; the predicate does not discover them.

Before transfer, the base has no residency credit:

```sh
B=/p0/busybox
GATE=/run/p0/native-memory-admission.awk
STARTUP_RUNTIME=252474029
STEADY_RUNTIME=118256301  # old retained copies + 16 MiB core allowance

"$B" awk -v phase=prestage \
  -v base_bytes=682305938 -v base_resident_bytes=0 \
  -v guest_mib=1536 -v cow_cap_mib=256 -v backend_mib=8 \
  -v startup_runtime_bytes="$STARTUP_RUNTIME" \
  -v steady_runtime_bytes="$STEADY_RUNTIME" \
  -v gpu_shadow_mib=256 -v host_reserve_mib=128 \
  -f "$GATE" /proc/meminfo
```

After the early-release runtime has been independently qualified,
`STEADY_RUNTIME=16777216` represents the same 16 MiB core allowance without
those original input copies. Startup reservation stays unchanged.

Immediately before launch, the verified base is already charged to live
`MemFree`. On the accepted 4 KiB RAM filesystem with no swap, obtain its actual
allocated extent as `stat -c %b` times 512 bytes. Pass that measured count with
`phase=poststage`, retaining the same total base size and other reservations.
The tool reserves any remaining page-rounded extent, avoiding a second charge
for data that is already resident. It rejects a pre-stage credit, an extent
larger than the rounded file size, or an extent not aligned to 4096 bytes.

The caller must verify the exact base SHA/size, regular-file and RAM-filesystem
identity, stable metadata and sole ownership. `stat` blocks alone do not prove
those properties. A new COW file must not already be charged to the snapshot
for the exact accounting shown here; the full COW cap remains reserved and
cannot be replaced with just its current sparse usage. All saved configuration
and recovery checks in the actual launcher remain separate required gates.

The old prepared S31 launcher's `MemAvailable >= 1900000 KiB` check is not a
substitute for this capacity calculation. Do not execute that historical RAW
launcher with the new compressed design.

## Alternatives retained for continuity

The recovered native kernel config has `CONFIG_BLK_DEV_NBD=m`, and the accepted
host BusyBox lists `nbd-client`. A matching available `nbd.ko` and an owned NBD
server were not established by the retained receipts. The existing RAW backend
requires a regular file and explicitly rejects `/dev/nbd0`. Removing that check
would discard an existing ownership boundary. A separately mounted filesystem
over a standard NBD client could expose a regular image, but it needs its own
qualified module/server/locking/lifetime chain.

NFSv2/v3 with lockd/SUNRPC and CIFS/SMB2 are built into the recorded kernel, so
an owned ordinary network file is another host-side alternative in principle.
No configured export/share or tested interruption/locking behavior was found.
Neither alternative is needed for the compressed-base candidate; no package,
module, mount, share, firewall or laptop network setting was changed here.

## Verification

```sh
python3 tools/p1/test-native-memory-admission.py --output /tmp/new-memory-controls
```

Tests verify the historical deficit, explicit early-release planning, unchanged
decisions under arbitrary Cached/MemAvailable values, equivalent pre/post
staging, partially allocated base extents, startup dominance, exact byte/KiB
boundaries, missing/duplicate/malformed fields, unsupported guest RAM, swap and
over-credit refusal. The local receipt records its actual awk implementation;
before first physical use, run the reviewed script with the accepted BusyBox
and preserve its exact JSON/exit status. An arithmetic fit is a necessary
condition, not a completed Linux/KDE or hardware-acceleration result.

Primary kernel references:
[meminfo fields](https://github.com/torvalds/linux/blob/v4.9/fs/proc/meminfo.c),
[free/CMA page accounting](https://github.com/torvalds/linux/blob/v4.9/mm/page_alloc.c),
[ramfs residency](https://github.com/torvalds/linux/blob/v4.9/Documentation/filesystems/ramfs-rootfs-initramfs.txt).
Skrillex sources: `tools/linux/replay.c`, `replay_profile16.c`,
`replay_kernel_zstd.c`, `source/virtio_gpu.c`, `linux_direct16_abi.c` and
`linux_direct16_layout.c`. The accompanying evidence packet records the actual
input values, source identities and qualification scope.
