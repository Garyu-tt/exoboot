# P1 continuation — Proshka, 18 December 2026

The active target is unchanged x86-64 Linux reaching KDE on the physical
Nintendo Switch, then verified graphics acceleration. Preserve original kernel
and distribution packages. Hardware adaptation belongs in Skrillex, Exoboot
and their native backends. Continue Windows/other guest compatibility under
the same rule. The accepted `/init` and shell results are milestones.

## Recovered development state

Exoboot PR #287, commit `383b570d87ad35225b56b9809fd72fb9a4130d69`, was the
published starting point. Local `14dd04e` preserves 289 additional files from
the previous snapshot, including the complete native-v2 build recipe and
receipts, qualified sparse-copy tools, native network timing evidence and the
original hosted desktop preparation. Raw evidence bytes and hashes were kept.
The old checkouts and other agents' build directories were not overwritten.

Local `f5a37b9c62a65efcd839c8c9107c653c12c72b13` includes the independently
qualified NCM guard from [PR #289](https://github.com/Garyu-tt/exoboot/pull/289).
Its initial 22 offline controls include three regressions that fail the older
helper: repeated termination during rollback, original-gadget modification
before detach, and dangling ownership links.

Skrillex continuation is [PR #1704](https://github.com/Garyu-tt/skrillex/pull/1704).
The recovered native v2, connected software frame receiver, latest input work,
SHUFPD compatibility fix and native cache prefix optimization are integrated.
The ARM64 candidate source is `37c66b9c6fd4dbb337d325592789675758e9b64f`, tree
`e39c1599cfdcc39d8d88baa26dfc7a2dbc14d30e`. Source equality is checked by tree;
GitHub API commits have different metadata from local commits.

## Physical S30 final result

The complete archive is now in
[physical-s30/final-01](evidence/p1-stock-gpu-20261218/physical-s30/final-01/).
Archive SHA256:
`f55ac429588c485363f8f7bbcf5d065e2e95f13f0ff7cfc40755b579ba8765b2`.
The serial export was assembled and SHA-verified before extracting regular
evidence files. The FIFO was not restored as a live endpoint.

S30 used the original Ubuntu kernel with a diagnostic driver-only initramfs,
source `d664a40d456fafca979ea6f6ea6b8cac2b570455`, runtime SHA256
`73cde071b1df44047c75026a5f0f21c2a214a6b7aca2f181cb653e6886845df8`.
The original guest `virtio_gpu` driver loaded, advertised one scanout and two
capability sets, and created `virtio_gpudrmfb`. Its nonce-bearing output states
`driver-load-only guest-rendering-and-presentation-unqualified`. The final
launcher raw status is 143 from the outer deadline. Last printed retirement
is 3,384,469,955; it is not an exact final instruction count.

The original host remains boot
`6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6`. S30 launcher/runner have exited. A final
read-only process inventory confirmed no guest runner. The remaining native
network process is the previously prepared wpa_supplicant with an empty
configuration, not a guest or an authenticated Wi-Fi link.

## First complete hosted Ubuntu result

The recovered final record is in
[first-run-final-01](evidence/p1-stock-ubuntu-hosted-20261218/first-run-final-01/).
The original full rootfs attempt ended at 09:12:36 UTC, exit 3, after
1,877,687,104 retired guest instructions. The stop is unsupported opcode `66`,
RIP `0x748ed995c2d0`. The disk is unchanged from its original hash; no systemd,
login, desktop or guest rendering result was accepted.

The original ld.so contains SHUFPD at the corresponding page offset. The exact
29-instruction original loader fragment now passes on host and AArch64, with
independent native-x86 comparison and fault controls. Original full-run byte
redaction prevents claiming proven live attribution. A fresh complete run uses
the new runtime and a connected software display under
`/srv/mirbi/memory/projects/p1-proshka-20261218/stock-desktop-capture-01`.
Inspect its actual result before advancing acceptance.

## Physical transport finding and next launch

The original NCM helper was staged by exact hash in RAM. Its first start refused
before ConfigFS mutation: all 18 inventory attribute files had new inode
numbers despite unchanged type, path, device and bytes. All nine directories
and the literal ACM symlink retained their identities. The seal passed all ten
entries and the original ACM binding remained functional. This is a real
ConfigFS attribute-lifetime behavior missed by ordinary filesystem fixtures.

The correction retains strict directory/link identity and exact attribute
type/path/device/value comparison. It must pass an inode-churn control and
negative directory/link replacement controls before a fresh physical attempt.
Do not edit or reuse the previously sealed helper/attempt. Do not disable the
guard to repeat the operation. Only the current serial owner performs USB
re-enumeration, Windows-parent verification, challenge confirmation or rollback.

Full disk transport is still required. The source rootfs is 3,221,225,472 bytes,
SHA256 `32cf6249beec88a14072c836c8da97bfd145e6f7ecbd71a21310e3988010b202`.
Its 64-KiB sparse-copy occupancy estimate is 1,880,293,376 bytes. A prior
physical control proved GNU dd sparse output on a separate small tmpfs;
the existing `/run` rootfs is ramfs and does not provide equivalent hole
accounting. A new full-image tmpfs must have a checked memory budget. At the
14:16 UTC read, MemFree was 3,481,124 KiB, MemAvailable 3,891,120 KiB, no swap.
Reserve guest RAM, native GPU/CMA, filesystem metadata and growth; do not treat
the apparent sparse file length as its RAM cost or reclaimable ramfs as free.

## Scope and rollback

Physical S27 shell, S28 dynamic userspace, S29 Alpine/block I/O and S30 original
GPU-driver loading are separate accepted scopes. QEMU KDE and native NVIDIA
presenter controls are useful component evidence. None demonstrates KDE or
accelerated guest rendering on the Switch.

Keep S27's exact kernel/initramfs/runtime bundle, working A-slot, common IPL and
SD unchanged. New attempts use fresh RAM directories, explicit source/input
hashes, bounded execution, preserved logs and a verified serial owner. Do not
delete original evidence to free memory without first identifying and safely
exporting that exact data. See the [shared queue](P1-TASK-QUEUE.md).
