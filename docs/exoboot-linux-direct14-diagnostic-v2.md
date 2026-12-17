# Profile 14 diagnostic v2

`EXO_R228_PROFILE14_DIAGNOSTIC=1` is an isolated physical qualification
image. It reuses the authenticated profile-14 transport and fixed memory
layout, but uses management version 2 and the distinct runtime path
`skrillex/linux-direct-elf4-progress-v2.bin`. Version-1 firmware, commands,
asset digest and strict content verifier remain unchanged.

The diagnostic asset contract pins the 2 MiB progress runtime to SHA-256
`f14742d0fb014d0a3486f9ed3d4cf4c3136b5c98a6f9d579dc34e2207a52ecb6`.
For the reviewed R02 source state, the corresponding 769,029-byte diagnostic
Nyx image is pinned to SHA-256
`e5e0815d04ffde2625fecc7b9cfddd3e8290d7e81ecd5b599eeae39413efa24c`.
For comparison, the standard runtime remains pinned to
`70cfe0f3896bd819ea04165d2196bbe4f6db4b926559a72d920ac00c20a1511f`,
and the 768,269-byte standard profile-14 Nyx image is pinned to SHA-256
`b05d1a5a4500880ea30186a513e26fd2a4b6bb9bfde7df40f4044a9736056166`.
Two independent clean builds reproduced each current R02 image. These are
build-only receipts: the R02 artifacts have not been physically qualified
and do not replace the receipt of an earlier hardware trial.

For provenance, the earlier 628,981-byte diagnostic receipt remains
`dc06e5c52ecf5bd24f392a097f2361aeea1b908a120c0784fe6220e6083f10c6`;
the earlier standard profile-14 receipt remains
`ae23c9819c1462de7009da6701b75e59821eeeb0bdecf9b479c025f250f97617`.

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
