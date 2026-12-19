# Native05 physical qualification inputs and S34 plan

The S34 section below records the initial native05 plan. The current candidate
uses native06 with the PF continuation repair; see
[`../p1-native06-s34-plan/HANDOFF.md`](../p1-native06-s34-plan/HANDOFF.md).
Native05's CPU-control evidence and preserved backup inventories remain valid
within their stated scope.

Owner: `/root/repo_state`; branch from Exoboot
`9f3b42caefdaa6d5a5336fa8f2376e1854c983dd`.
No Switch, USB, serial, guest launch, stop, deployment or rebuild occurred.
Native03/04/05 originals and the active S33 remain untouched by this lane.

## Small reciprocal control — plan only

The existing frozen native05 control is:

`/mnt/c/Users/mIrbI/Documents/Exoboot-Skrillex-Continuation/cab492c50379/p0/p1-runtime-probe-bbd0941-05/build-01/make/aarch64/x64-sse-approx`

- File size: 1,130,608 bytes; page-rounded file size: 1,134,592 bytes.
- SHA256: `ea5758523a8c942fd31b82abb18785b2baa715347fc1cfb1ceee85f81b16a9bc`.
- AArch64 ET_EXEC; no PT_INTERP or PT_DYNAMIC, so no external dynamic libraries.
- Page-rounded LOAD segments total 966,656 bytes; conservative image-address
  span including the intervening gap is 1,077,248 bytes.
- Source: Skrillex `c6e936090dc7676cd1d82a3ee2c4057ddb241b93`, tree
  `b2d7cef0308d80d9006dae30a287694100a0ca99`.

`reciprocal-control-input.json` seals the binary ELF inspection, six relevant
source files and the existing frozen QEMU output. Those source hashes also match
the local files used for this resource analysis. No new control was executed.

The fixture uses 40,960 bytes of guest RAM arrays and a 16 KiB numeric corpus,
plus CPU/fixture state. Each runner call has a one-instruction budget and frees
its call-local resources. The owned cache is capped at 512 KiB, including its
executable mappings; separately allow one transient mapping up to 64 KiB before
insertion/eviction and 64 KiB emission scratch. This test has no fixed 8 MiB arena,
thread creation, guest disk, GPU, input or networking backend. ARM compilation
excludes the x86 hardware signal-oracle branch.

A conservative future plan is a **32 MiB RLIMIT_AS**, **1 MiB stack**, zero core
limit, **30-second CPU limit**, low priority (`nice +19`) and a private **60-second wall watchdog with
2-second grace**, affecting only this control process. Reserve **40 MiB extra**
for its capped address space, staged file, records and host overhead above the
unchanged 128 MiB host reserve and CMA, after S33 closes. These are proposed enforced bounds, not measured RSS
or a proof that an arbitrary libc/kernel will fit. Unsupported resource-limit
operations must refuse; do not silently relax caps to obtain a pass.

The active-S33 credit proposal was withdrawn: RssAnon alone does not prove a
stable private mapping covered by the reservation. The prepared control refuses
while S33 remains active. After its recorded completion, require a fresh
`MemFree - CmaFree >= 168 MiB` snapshot, zero swap and no known guest runtime.
There is no RssAnon, page-cache, file, COW or theoretical offload credit. Record
the original PID 20200/starttime 8209942, boot and runtime identity before and
after any later control. Never stop or signal S33 to run this CPU-only check.

Success requires exit zero and this exact line, including both runner modes:

`Legacy RCP/RSQRT: hardware=0 API=59160 guest=23664 faults=72 PASS`

Here `hardware=0` means the x86-host hardware oracle is excluded on ARM; it does
not identify whether the ARM process ran physically or under QEMU. Root must
record that execution provenance independently. This test does not qualify the
fixed runtime cache, a Linux boot, graphics, KDE or performance.

## S34 launcher candidate

`tools/p1/launch_stock_compressed_s34.sh` derives from unchanged S33 and pins
the independently audited native05 binary, manifest, sums and transfer amount:

| Input | SHA256 / value |
| --- | --- |
| Binary | `801b089f31d9577c189ceae8c89c4b3fc68ddc50445df8d5ec942f4ac7c490b7` |
| Manifest | `66997d560f4a40c6052648622ace94f1f5f516b80854cc6c77c928e71e943cf8` |
| Sums | `7f459f1a521a214f1d24484078cecc198998f816315cdc10ce13ff851d0352b7` |
| Runtime archive | `af40494b016a53263ca8bc76d1a9739879b12ad0ab5ffc854e31a7ad17513e3c`, 6,782,811 bytes |
| Page-rounded transfer plus 4 MiB work allowance | 19,968,000 bytes |

The target root is `/run/p0/p1-stock-amd64v1-s34-01`, with sample-34 and a new
private 128 MiB COW. It reuses `/run/p0/p1-stock-amd64v1-s32-01/initrd.img` and
the original resident immutable S31 compressed base. It does not transfer files,
offload old data, stop anything, send input or trigger capture.

**Predecessor raw status and end time intentionally remain placeholders.**
Prestage and launch refuse until root records the actual S33 result and replaces
both. The other predecessor pins are PID 20200, starttime 8209942 and boot
`6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6`. The recorded stat PID/starttime must match,
and even a reused live PID causes refusal. No outcome is preclassified as an
owner stop, a guest failure or a successful boot.

The inherited core/guest/backend/GPU/host budgets remain unchanged. S34 always
adds a separate **8 MiB capture reserve**, even when capture is disabled:

- Prestage: 128 MiB host + 8 MiB capture + 32 MiB transfer = **168 MiB**.
- Poststage/final child check: 128 MiB host + 8 MiB capture = **136 MiB**.
- Guest 1536 MiB; COW 128 MiB; backend 8 MiB; startup runtime 280 MiB;
  steady runtime 24 MiB; GPU shadow 256 MiB, all unchanged.

Current `plan` mode is read-only and works before predecessor pins exist.
An optional second argument `--capture-once` is accepted by plan/prestage/launch.
It only configures the future runtime; it never sends SIGUSR2. The flag is saved
in the sample and passed to the sealed child, which verifies agreement.
Inherited EXO_NATIVE_CAPTURE_DIR is cleared at script entry and before the
runner. Only the explicit option exports the fixed fresh sample-34/capture-01
directory, created with mode0700 after the child's final memory admission.
Default mode leaves the capture environment unset.

At fixed 720 x 1280 output, the known RGBA/row allocation plus one PPM consumes
6,453,376 bytes before metadata/allocator/filesystem overhead, within the added
8 MiB envelope. Final hard links do not duplicate image data pages. Any later
capture must use the confirmed runtime PID from its configuration log, after
independent Plasma readiness, and retain the existing physical/evidence limits
from docs/presenter-capture/HANDOFF.md. A composed image is not panel observation.

## Redundant native03 backup completed on laptop

Fresh directory:
`/mnt/c/Users/mIrbI/Documents/Exoboot-Skrillex-Continuation/cab492c50379/p0/p1-native03-backup-bbd0941-01`

`native03-integrated-runtime-arm64-addon.tar.gz` is 6,553,039 bytes, SHA256
`6b7e741a63a2bfa91b647a97516f668cbd575e9bc411f9dc28f468ca4714620e`.
It was copied once, file-fsynced and independently re-read. Original identity
and hash were checked before/after; all payloads match the sealed03 receipt,
manifest, sums and unchanged source runtime. The actual inventory is **24 regular
files plus 4 internal symlinks**; the newer native_source_archive.py member does
not exist in03. `native03-backup-audit.json` contains the complete inventory.

Archive plus extracted regular-file page allocations total **15,290,368 bytes**;
adding a separate 4 MiB control/work allowance gives **19,484,672 bytes**. These
are rounding calculations, not measured freeable physical memory. Root must
compare exact physical files/inodes/residency and absence of process mappings
before any reversible offload. Preserve S32/initrd.img, all samples/logs and COW
backups, shared EGL/VirGL inputs, and all native04/05 files. No target deletion
or backup restore was performed here.

## Offline checks

`python3 tests/stock_s34_plan.py` passed **27 controls**: strict capture-option
parsing and inherited-environment isolation, unresolved/missing/mismatched
predecessor records and live PID refusal, plus exact/one-KiB-below memory
boundaries for both phases and capture options using the real extracted
capacity function and unchanged admission AWK on synthetic records.

Shell syntax passed. Only `plan` was executed; host ownership, actual mounts and
target capacity are not asserted by these fixtures. The test supports later
observed predecessor pins and continues to check unresolved negative controls.
`offline-controls.json` seals launcher/test hashes. SSE agent independently
reviewed the frozen launcher diff and reciprocal resource analysis read-only,
finding no blocker. Root still owns the observed predecessor pins and every
future physical action.
