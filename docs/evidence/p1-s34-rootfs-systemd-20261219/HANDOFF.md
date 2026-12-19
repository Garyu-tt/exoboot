# S34: original Ubuntu rootfs PID 1 reached, precise LEA stop preserved

Recovered from the existing physical Switch on 2026-12-19 at 12:14–12:15 UTC.
No guest restart or signal was sent. The same host boot and all four recorded
owners were checked through the existing serial queue. S34 had closed naturally
at **02:08:47 UTC**, with raw status **3**, before its four-hour wall limit.

## Actual physical result

- Switch boot: `6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6`.
- Start: `2026-12-18T23:36:13Z`; runner PID `31202`, start tick `8978916`.
- Runner, supervisor `30715`, memory observer `31209`, and launcher `30715`
  were absent at recovery; closure records and the supervisor marker agree.
- Native06 runtime SHA256:
  `4c65312c115d0bdb65d4b6386d306d445dd9a66af54786e7682488037737476d`.
- Final: **4,002,764,588 retired guest instructions**, **497,125 calls**,
  **9,152.084170468 seconds** in the runtime monotonic record.
- Stop: unsupported instruction, RIP `00007ae371ec7aaf`, opcode `67`,
  accounting fault zero. The reported memory field is not evidence that this
  LEA performed a memory access.

`serial.raw.bin` preserves the exact original line endings. After the previously
confirmed initramfs `/init` and udev, it records essential drivers completed,
all premount scripts completed, ext4(vda) mounted read-only with the original
root UUID, local-bottom and init-bottom completed, then:

```text
[  392.538742] EXT4-fs (vda): mounted filesystem 8f40a6a7-43c6-40df-8fe1-000000000002 ro with ordered data mode. Quota mode: none.
[  416.083164] systemd[1]: Inserted module 'autofs4'
```

This is execution of rootfs systemd as PID 1. It is not KDE acceptance.
Native presenter closed with two clear frames and **zero resource frames**;
capture reported `closed_without_resource`, code 125. Virgl submitted no guest
commands. Guest block I/O read 17,826,816 bytes and wrote 0 bytes.

## Exact instruction attribution

The final complete 15-byte fingerprint is
`cd09d8be73d9611ac1ade7f1663008ca33bc5ba9a35140c7b65c9a3fc2783e3d`.
It matches the original libc member at file/ELF virtual offset `0xc7aaf`:

```text
67 8d 51 ff             lea edx,[ecx-0x1]
31 d1                  xor ecx,edx
21 c8                  and eax,ecx
```

The original root ext4 image was opened through **read-only debugfs** to extract
`/usr/lib/x86_64-linux-gnu/libc.so.6`. Its 2,125,328 bytes have SHA256
`8db37cf3f2169f59a0f07ef1fea308c35656668c64c8ff294e1860f4121eb161`, identical
to the original initramfs member. The disk identity, size, mtime and ctime did
not change. `root-libc-attribution.json` retains argv, output and exact window;
the whole-image hash provenance is the closed hosted run, not a new whole-image
hash claim. The stripped ELF nearest-symbol label is not a function attribution.

The independent hosted native06 reference run also closed naturally at 01:53:27Z,
with 3,963,995,905 retired instructions and the same 15-byte fingerprint at its
different ASLR address. It reached the same rootfs/PID1 serial marker. This
supports reproducibility of the unsupported instruction, not identical replay,
performance equivalence or physical qualification of hosted graphics.

The original Ubuntu kernel, initramfs and root filesystem remain unchanged.
The reserved correction is in Skrillex's LEA decode/emission and must cover
EA32 wrapping, destination widths, unchanged flags and absence of memory access.
Native08 was already frozen at source 64c5419c / builder 4ba150e7; it does not contain
this later correction and must not be presented as resolving this stop.

## Full preservation

The physical exporter required the actual closure, all owners gone and 432 MiB
non-CMA free memory. It verified source contents and device/inode/size/mtime/
ctime/link identities again after compression. Reading the sparse tmpfs COW
can allocate zero pages; allocation counts are separate from content identity.

| Artifact | Bytes | SHA256 |
| --- | ---: | --- |
| Original full archive, 62 members | 842301 | `d8cec24cebd0c9ac2fa114cc35d7856cd183700eae03d8d07a4f966378285ba8` |
| Entire COW member | 134164480 | `4135eac2e9507f8182d97c1de485bbb38e4a081755f21d794e58de2e6a47b8f7` |
| Repository sample archive, 56 files | 649751 | `32d7a7e906051d311d5acb8c4b31a35b76cc98691d4f590ea9495e75671c3ff7` |
| Exact final serial | 26638 | `e6177578b453ef6e1d2ec7ebbd1f7114013eadf3761d2ff25771a2d8c74670f6` |

The full archive was received and independently extracted/read back on the
Windows/WSL laptop, this working environment and the persistent Yoda server.
All 62 members, complete gzip CRC, original runtime/launcher/input seals and COW
hash passed. `local-verification.json` contains the full inventory. The repository
sample archive contains all 56 physical sample files; the COW remains in the
full archive at both owner storage locations:

- Laptop: `Documents/Exoboot-Skrillex-Continuation/cab492c50379/p0/p1-s34-final-643a-01/download-01/s34-final-01.tar.gz`, with full extraction in `verified-01`.
- Yoda: `/srv/mirbi/memory/projects/p1-proshka-20261219/s34-final-643a-01/s34-final-01.tar.gz`, with full extraction in `verified-01`.

The initial exporter invocation failed before entering the script because this
BusyBox has no `nice` applet. Its status 127 and logs were preserved; the verified
second invocation used the same sealed exporter directly and returned 0. The
initial oversized read command was refused by the 800-byte serial helper before
queueing, then shortened. Neither failure restarted or changed the guest.
No COW removal/unmount or successor guest launch had occurred at this checkpoint.

Next: qualify the LEA correction against actual AMD64 and both backends, build
its own ARM64 artifact, run physical CPU controls, and then start a new guest
sample with the original inputs and a fresh COW under the existing admission.
