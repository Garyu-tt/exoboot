# Profile 14 cache/MMU diagnostic v3.1

## P0 source build receipt

The current CI firmware pin is measured from P0 source
`47862dbe3d097b8d97ebcf8e74e0f42cfa801fab` with devkitARM GCC 16.1.0.
Only documents changed after the shared trial-policy source change `0bc47633`.
The [P0 receipt correction](evidence/p0-physical-linux-20261217/nyx-ci-receipts/README.md)
preserves the original CI failure, reused completed CI builds, exact arguments,
toolchain hashes and the separate clean-build ledger.

| Configuration | Nyx bytes | SHA-256 |
| --- | ---: | --- |
| Profile 14 cache/MMU v3.1, legacy trial policy | 824965 | `9a77de0020653ae16886865e36d6758a723576443de5b25d4541a61b9393aca8` |

Two fresh isolated builds produced identical BIN and ELF files. Their exact
logs, 23 existing warnings per build, and the three passing affected source
checks are retained in the P0 receipt directory.

This is the existing CI configuration with `EXO_R228_PROFILE14_TRIAL_B`
omitted. It is build-only and does not authorize changing working slot A.
The optional protected-A/trial-B image has a different receipt. Runtime
digest, authentication, CPU/cache/thermal checks and non-confirming trial hold
retain their existing contracts. The historical deployment directions below
describe the older trial-A qualification; the current owner requires working A
and the common IPL to remain unchanged.

## Historical B130 integration build receipt

The B130 integration CI Nyx pin came from source
`8ecee23e1cfec7d658bda75b9b80017c62e6e3f6`, built with devkitARM GCC 16.1.0.
The [final build ledger](evidence/b130-takeover-20261217/nyx-final-builds.json)
records the exact arguments, tool hashes, artifacts and warnings.

| Configuration | Nyx bytes | SHA-256 |
| --- | ---: | --- |
| Profile 14 cache/MMU v3.1 | 824957 | `6fe356936f1dc18f9ab0fb2dc14309854d370a0a6f7b231d9ef2db1c62f702c2` |

This row records one clean build. The same eight-build matrix also includes
two clean default builds and two clean LD16 banks builds; each pair produced
identical Nyx binaries and ELFs. These results are build-only. No hardware
test or deployment was performed; working slot A and the common IPL remain
unchanged. Runtime digests and path contracts retain their existing values.

## Historical R01 receipt and runtime contract

`EXO_R228_PROFILE14_CACHE_MMU=1` selects an isolated physical qualification
image. It reuses the authenticated profile-14 transport, full-fan/TMP451
fail-safe and checked CPU/cache cleanup from diagnostic v2, but pins management
version 3 and the distinct runtime paths:

- `skrillex/linux-direct-elf4-cache-v31.bin`
- `skrillex/linux-direct-elf4-cache-v31.bin.part`

Two independent clean Skrillex builds produced the same exact 2 MiB runtime:

- size: `2097152` bytes
- SHA-256: `fc396a9f7adae01b340dcc32c765ae4bb3ac599532fc4bd2a507ca361226a90e`

The digest is pinned atomically in the firmware header, host client, tests and
CI receipt. Two independent devkitARM builds of the R01 integration with
[the versioned path change](https://github.com/Garyu-tt/exoboot/pull/245)
produced identical local Nyx images.

- size: `671565` bytes
- SHA-256: `815a109ffe842b2d684e852f9792fef3c2745149c745557afafc456fb0d3ccc8`

The R01 workflow checked these build values. Physical qualification is pending.
The original v3 runtime must stay at its existing path. On the first v3.1
trial with the separated paths, require an idle session, zero received
bytes, the exact expected runtime digest, an all-zero observed digest and
`MISSING` at the new path before staging. A mismatch still blocks upload.

Standard v1 and progress v2 remain separate and retain their existing runtime
digests, paths, management versions and strict verifier. v3 keeps the same
fixed input/report ABI, asset protocol version 1, MEAPI opcodes, 137-word
snapshot, 600,000 ms deadline and immutable kernel/initramfs assets.

## MMU progress evidence

The existing `LDP2` eight-word journal layout and CRC32C are unchanged. v3
extends only its compile-selected phase ceiling:

- 17: `MMU_BEGIN`
- 18: `MMU_READY`
- 19: `MMU_FAILED`

Diagnostic v2 continues to reject phase 17 and later. A valid v3 record remains
diagnostic evidence only: it cannot turn a timeout or failed lifecycle into
PASS, and `linux_boot` remains false until a real physical Linux userspace
marker is observed. Normal successful completion still requires the unchanged
strict report and clears progress words 88 through 95 before STOP.

The cache/MMU runtime assumes the checked Exoboot handoff: BPMP cleans and
invalidates the fixed runtime/assets/input ranges before releasing cold-reset
CPU0. Firmware does not describe or authorize any broader memory map.

The follow-up runtime keeps executable code and private guest state WBWA, but
splits the 2 MiB runtime block through a dedicated L3 table. Its single 4 KiB
mailbox/input/progress/runtime-state/STOP page is identity-mapped as Normal
Non-cacheable and XN. `MAIR_EL3` is therefore pinned to `0x44ff`: Attr0 `0xff`
for Normal WBWA and Attr1 `0x44` for Normal Non-cacheable. The v3 progress
readback records the low 16 bits as `0x44ff`; ordinary mailbox stores followed
by `DSB SY` no longer depend on A57 data-cache clean visibility.

## Build and physical safety gates

The v3 image requires both `EXO_AB_TRIAL_HOLD=1` and
`EXO_CCPLEX_CHECKED_POWER=1`. It cannot be combined with the standalone v1/v2
Make selectors, profile 7 or the experimental watchdog. The watchdog remains a
parallel development track and is not a prerequisite for this bounded trial.

Deployment is limited to unconfirmed slot A while verified slot B stays
running/confirmed and journal-valid. Stage and read back A, run `ab-preflight`,
activate it only as a trial, send START once, capture status/snapshot, and let
the normal trial sequence roll back to B. If MEAPI does not return after the
bounded deadline, request a manual PicoFly reset. Never confirm A during this
qualification and never write NAND or eFuse.

Distinct host commands are:

- `profile14-cache-v3-assets-status`
- `profile14-stage-cache-v3-asset`
- `profile14-cache-v3-assets-abort`
- `linux-direct14-cache-v3-start`
- `linux-direct14-cache-v3-status`
- `linux-direct14-cache-v3-snapshot`

## First physical v3 result

The [v3 trial](https://github.com/Garyu-tt/exoboot/pull/232#issuecomment-7677673518)
used 628,973-byte Nyx with SHA-256
`483f48e012760fca3b48232a121a111f50ebd526b04d61e72802c7eeaec06a2f`
and runtime `1647f15be60a54eb9a392e856d7930cf46492598a7cca69767582ea986734cc2`.
The first physical Switch trial completed the strict profile-14 runtime
content: 542,408 x86-64 instructions retired in 10,541 runner calls, the
expected page fault was recovered, ELF4 was observed, the report passed all
nine predicates, `CurrentEL` was EL3, no AArch64 exception was recorded, and
mailbox word 136 contained `STOP`. The immutable snapshot SHA-256 was
`e46df76cf80e93be5ef2a0789e7c890351121820a543276bfc28b98264767ee0`.
The trial returned to confirmed B at journal sequence 45. Linux boot remains
unverified.

The lifecycle still timed out at 600,003 ms because the polling path did not
observe STOP before checked CCPLEX shutdown. That result does not uniquely
prove failed cache visibility: the old loop slept to the deadline and then
exited without one final invalidate/read, leaving a sub-poll-interval blind
window. The v3 follow-up therefore takes exactly one additional bounded STOP
sample at the deadline, before declaring timeout. It does not extend the guest
execution by another polling period. Skrillex separately maps the single 4 KiB
mailbox/STOP page as Normal Non-cacheable to address the second hypothesis.

## First physical v3.1 trial

The [follow-up](https://github.com/Garyu-tt/exoboot/pull/237#issuecomment-7678356298)
used the 629,093-byte Nyx image with SHA-256
`d2ee0224d065c58823ceafbda48d7422b2ecf5e8ea968b6e66b01e16b3385529`.
It still looked up `skrillex/linux-direct-elf4-cache-v3.bin`. The previous
runtime at that path caused `ASSET_BEGIN` to return `CANONICAL_MISMATCH`
(detail 6). The session stayed idle with zero bytes received. START was
never issued. Two reloads returned the board to confirmed B at sequence 49.
The post-deadline polling fix has no execution result from this trial.
