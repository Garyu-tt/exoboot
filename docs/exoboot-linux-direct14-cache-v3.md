# Profile 14 cache/MMU diagnostic v3

`EXO_R228_PROFILE14_CACHE_MMU=1` selects an isolated physical qualification
image. It reuses the authenticated profile-14 transport, full-fan/TMP451
fail-safe and checked CPU/cache cleanup from diagnostic v2, but pins management
version 3 and the distinct runtime paths:

- `skrillex/linux-direct-elf4-cache-v3.bin`
- `skrillex/linux-direct-elf4-cache-v3.bin.part`

Two independent clean Skrillex builds produced the same exact 2 MiB runtime:

- size: `2097152` bytes
- SHA-256: `1647f15be60a54eb9a392e856d7930cf46492598a7cca69767582ea986734cc2`

The digest is pinned atomically in the firmware header, host client, tests and
CI receipt. Two independent clean Exoboot builds then produced the same Nyx
image:

- size: `628973` bytes
- SHA-256: `483f48e012760fca3b48232a121a111f50ebd526b04d61e72802c7eeaec06a2f`

CI checks both exact values before qualifying a physical candidate.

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
