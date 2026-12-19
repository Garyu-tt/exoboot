# S35 running observation and original-guest diagnostic preparation

This directory retains a time-bounded observation of the existing S35/native09
run. It does not record completion or launch another guest. The source remains
Skrillex `df4adc4b074d9fbe96ec29cff298e11bec175c58`, tree
`c96942e46fef49eeeed87a64275fe843457df393`; runtime SHA256 is
`fb8a4596ec982a44f02a414ac8a626ac1b82ce351cbeb80284e4d49d4681306b`.

## Physical boundary

- Command 0144 observed actual `/proc/24167/stat` in state R at 13:55:50 UTC,
  start tick 14055166, supervisor 23656 and the same Switch boot
  `6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6`. Raw status and end UTC were absent.
  The complete serial response retains its original CRCRLF/terminal bytes.
- Observation 013 at 13:56:12 UTC contains all five VirtIO-MMIO registrations:
  block at `f0000000` / IRQ 5, network at `f0002000` / IRQ 7, GPU at `f0003000` /
  IRQ 9, and inputs at `f0004000` / IRQ 10 and `f0005000` / IRQ 11. Registration
  alone does not establish guest DRM, display-manager or rendered-frame success.
- Observation 026 at 14:09:12 UTC validates the same sample identity and reports
  **1,149,564,884 retired instructions / 146,193 calls** after
  **1,608.352813501 seconds**. It has `final=0`, `accounting-fault=0`, no terminal
  fault lines and no raw/end records. HTTP observations are not atomic snapshots.
- The observer owner record is WSL PID 57626, start 8135294, boot
  `099d7ab4-fe97-48db-b7f3-46d2128d2af7`. Root is the only physical operator.
  The retained serial boundary is command 0144 / cursor 229770. Read the live
  queue, observer owner/latest and actual process/terminal state before acting.

KDE, guest-rendered frames, full AMD64-v1 qualification and S35 passage beyond
S34's final address-size LEA remain unconfirmed. Original Ubuntu inputs are
unchanged. The earlier eight physical CPU-control passes and the original S35
launch remain in `../p1-native09-physical-s35-20261219`.

## Original guest corpus prepared for future attribution

`extraction-v2-result.json` is copied byte-for-byte, SHA256
`e025987d4247c58614816e9c7b502813e5514a4c8aa7a01020db1f5136350573`.
The bounded host-only extraction completed at 14:05:06 UTC: all 21 commands
returned zero. It extracted systemd, libsystemd-core, libsystemd-shared, libc,
the AMD64 loader, System.map and the original kernel. The 3-GiB root image's
SHA256 and complete recorded identity match before and after:
`32cf6249beec88a14072c836c8da97bfd145e6f7ecbd71a21310e3988010b202`.
No debugfs write mode or guest execution was used. This bounded corpus does
not claim a complete dependency closure.

`kernel-elf-extraction-result.json` retains the original successful nested tool
receipt. The unchanged kernel SHA256 is
`fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be`;
its extracted ELF is 66,692,624 bytes, SHA256
`f883f62f6ac4bc06f4e295f74f16fccf10eece84c249aee772b4297a70ddf390`.
`summary.json` exposes the parsed metadata beside the original receipt.
No original guest ELF, code fixture, `original-keccakf-round.bin` or its byte
encoding is included in this publication.

## Readiness maps and future closure tools

The graphics review maps the real MMIO device path and verifies the retained
static guest configuration evidence. The kernel PCI probe's fatal wording
alone is not evidence of a GPU blocker: the configured GPU uses MMIO, and the
same original QEMU guest control passed that message before a graphical
session. Host presenter initialization is distinct from guest-rendered frames.

The checkpoint review verifies that native09 has no complete persistent
CPU/RAM/virtio/COW save-restore path. It also records the real historical
same-ABI CPU/RAM donor and its missing modern-device contracts. COW and serial
archives are not executable machine checkpoints.

The graphics JSON contains the completed exact-head Exoboot Actions snapshot:
**68/68 success at `95526515b87367bc22bad181808f0289776cb245`**. That snapshot
belongs to the previous publication, not automatically to the next head.

Prepared tools are now retained under `tools/p1/export_closed_s35.sh` and
`tools/p1/verify_closed_s35_archive.py`, with 26 exporter and 47 verifier offline
checks and independent source reviews in `../../p1-s35-archive`. They require
the actual future raw status/end UTC, exact native09 provenance, owner/COW
guards and an observed archive size/hash. No real S35 closure or archive has
been established by preparing or publishing those tools. Root owns any later
execution and transfer.

`summary.json` records exact source-file sizes and hashes. The seven copied
JSON inputs retain their original bytes. `SHA256SUMS` seals every retained
file in this directory except itself.
