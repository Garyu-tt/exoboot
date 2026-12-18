# Profile 14 diagnostic v2

## P0 source build receipts

The current CI firmware pins reflect the shared trial-policy source change
`0bc476334cb1cb2ce09554523d420c6a3e4775f0`. The
[P0 receipt correction](evidence/p0-physical-linux-20261217/nyx-ci-receipts/README.md)
preserves the earlier failed comparison and its skipped steps. Standard
Profile14 is reused from two completed CI jobs at the same source/tree and
container digest. Diagnostic v2 is measured at
`47862dbe3d097b8d97ebcf8e74e0f42cfa801fab`, whose later changes are documents
only, using the existing pinned devkitARM GCC 16.1.0 toolchain.

| Configuration | Nyx bytes | SHA-256 |
| --- | ---: | --- |
| Standard profile 14, legacy trial policy | 824093 | `db7bd5247d5640fa7db76dfad9814c69cff21f122e0db981157441e3da55d0d3` |
| Profile 14 diagnostic v2, legacy trial policy | 824845 | `b745d7eaa312d16a0ea8a19ea349f358aec664510e117cc0d2a708f755dc06de` |

The two CI Profile14 BIN identities match. The two fresh diagnostic builds
match for both BIN and ELF; their existing 23 warnings per build are retained.
The historical B130 rows remain below with their original source identity.

These are build-only identities for the existing CI configurations with
`EXO_R228_PROFILE14_TRIAL_B` omitted. No firmware deployment or new physical
qualification belongs to this correction. The optional protected-A/trial-B
configuration has separate admission and build evidence. Working slot A and
the common IPL must remain unchanged; the historical trial-A directions below
do not override that requirement. Runtime pins, thermal limits, checked
CPU/cache cleanup, and non-confirming trial hold are unchanged.

## Historical B130 integration build receipts

The B130 integration CI Nyx pins came from source
`8ecee23e1cfec7d658bda75b9b80017c62e6e3f6`, built with devkitARM GCC 16.1.0.
The [final build ledger](evidence/b130-takeover-20261217/nyx-final-builds.json)
records the exact arguments, tool hashes, artifacts and warnings.

| Configuration | Nyx bytes | SHA-256 |
| --- | ---: | --- |
| Standard profile 14 | 824085 | `8373cfa4c8c93473b12749841b4ad5928230bbec4b82ced6b476b4db6138f486` |
| Profile 14 diagnostic v2 | 824837 | `fec4de15beeae105c16459db2f1152e05bf614128a0474f17bbcebeeea626a78` |

Each row records one clean build. The same eight-build matrix also includes
two clean default builds and two clean LD16 banks builds; each pair produced
identical Nyx binaries and ELFs. These results are build-only. No hardware
test or deployment was performed; working slot A and the common IPL remain
unchanged. Runtime digests and path contracts retain their existing values.

## Historical R01 receipts and runtime contract

`EXO_R228_PROFILE14_DIAGNOSTIC=1` is an isolated physical qualification
image. It reuses the authenticated profile-14 transport and fixed memory
layout, but uses management version 2 and the distinct runtime path
`skrillex/linux-direct-elf4-progress-v2.bin`. Version-1 firmware, commands,
asset digest and strict content verifier remain unchanged.

The diagnostic asset contract pins the 2 MiB progress runtime to SHA-256
`f14742d0fb014d0a3486f9ed3d4cf4c3136b5c98a6f9d579dc34e2207a52ecb6`.
For the reviewed R01 source state, the corresponding 671,445-byte diagnostic
Nyx image is pinned to SHA-256
`af25f0d686e05decddc93650b66aa5125990ba9c28a7ab8018abac38e60bc560`.
For comparison, the standard runtime remains pinned to
`70cfe0f3896bd819ea04165d2196bbe4f6db4b926559a72d920ac00c20a1511f`,
and the 670,677-byte standard profile-14 Nyx image is pinned to SHA-256
`79d8eedb3f17b75e97676b51d9213e49c52d9bec04fd5543aa3353540c41462c`.
These are deterministic build-only receipts; they do not claim a new physical
qualification or replace the receipt of any earlier hardware trial.

The image is build-gated by the non-confirming A/B trial hold and checked
CCPLEX power controller. It cannot be combined with profile 7 or the
experimental watchdog. The absolute deadline remains 600,000 ms.

## Progress evidence

Mailbox word 87 remains zero. Words 88 through 95 form one transient,
32-byte progress journal line:

1. magic `LDP2` (`0x3250444c`);
2. nonzero publication sequence;
3. phase in bits 0..7 and runner status in bits 8..15;
4. phase-dependent progress value: processed bytes in hash/zero/copy phases,
   retired x86 instructions in runner phases, otherwise zero;
5. runner calls in bits 16..31 and heartbeat in bits 0..15; runner calls
   saturate at `0xffff`, which is reported as a lower-bound sentinel while the
   final successful report retains the exact 32-bit count;
6. RIP low and high words;
7. CRC32C of words 88 through 94.

A valid record is diagnostic evidence only. It never upgrades a failed job.
The host returns raw immutable words even when the journal is torn or has an
invalid CRC. A normally completed runtime clears all eight words before the
strict report and STOP publication; the unchanged v1 verifier continues to
reject any nonzero padding.

A rejected diagnostic run retains its last valid phase through report and
`STOP` publication. This makes an input or I-cache rejection visible in the
checked post-stop snapshot without weakening the strict PASS predicate.

Only the diagnostic entry enables the A57 instruction cache and checks its
SCTLR readback. It does not enable the data cache or change the MMU setup. The
standard runtime entry is therefore unchanged.

## Thermal fail-safe

Before releasing CPU0, firmware sets fan duty 235, verifies the PWM duty and
performs a checked TMP451 read. It samples the sensor every 5,000 ms while
polling STOP. A single I2C failure or a reading at or above the conservative
project cutoff of 70 C ends the poll cleanly. The transaction still performs
checked CPU stop, final cache invalidation and snapshot capture. Full fan duty
is held through that cleanup and is retained on quarantine, sensor failure or
any cleanup-time reading at or above 70 C. Status names 235 as the armed duty,
not as an assertion that the fan was later released to a lower automatic duty.

The critical loop never invokes `manual_system_maintenance`, Minerva, LVGL,
RTC/battery work or tachometer RPM polling. Minerva concurrency requires a
separate A57 DRAM-canary qualification before any longer run.

Host commands are intentionally distinct:

- `profile14-diagnostic-assets-status`
- `profile14-stage-diagnostic-asset`
- `profile14-diagnostic-assets-abort`
- `linux-direct14-diagnostic-start`
- `linux-direct14-diagnostic-status`
- `linux-direct14-diagnostic-snapshot`

Slot A must remain an unconfirmed trial and confirmed slot B must remain the
rollback target. This profile does not authorize NAND or eFuse writes.
