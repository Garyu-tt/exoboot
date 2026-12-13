# R228 profile14 direct-Linux hardware checkpoint

`EXO_R228_PROFILE14_LAB=1` links a deliberately narrow physical diagnostic
job. It starts the pinned two-MiB Skrillex AArch64 runtime at `0xb0200000`,
runs the pinned x86-64 Linux decompressor in the reference interpreter, and
accepts only the immutable `#PF -> ELF4` profile14 report. This checkpoint is
not an EFI boot, a Linux `/init` result, or a general-purpose payload runner.

The build requires `EXO_AB_TRIAL_HOLD=1` and
`EXO_CCPLEX_CHECKED_POWER=1`, accepts only unconfirmed slot A while slot B is
confirmed, and never confirms A. It is mutually exclusive with profile7 and
the experimental watchdog build. The authenticated START request contains
only protocol version 1 and the fixed 600,000 ms deadline; paths, addresses,
sizes and timeouts are not host-selectable.

## Fixed assets and ownership order

The caller accepts exactly these SD paths and identities:

| Asset | Bytes | SHA-256 |
| --- | ---: | --- |
| `skrillex/linux-direct-elf4.bin` | 2,097,152 | `70cfe0f3896bd819ea04165d2196bbe4f6db4b926559a72d920ac00c20a1511f` |
| `skrillex/linux-direct-kernel.bin` | 17,334,784 | `d540850bfbf1beba3ded6b2965b9d0249b23fbcb3e90e7dc0845ac7ad86bc861` |
| `skrillex/linux-direct-initramfs.cpio` | 209 | `1d4f46893301bd15c214524dab0e44c33d79cf549bc0bb14711ab2224b548d40` |

The kernel exceeds the Tegra SE linked-list limit. Hashing therefore uses a
bounded streaming plan: synchronous `partial_start` for `0x00ffff80` bytes,
then synchronous `partial_end` with total `0x01088200` and the remaining
`0x00088280` bytes. A target assertion ties that pure limit to
`SE_LL_MAX_SIZE`.

The hardware transaction is driven by the same pure ordering helper used by
failure-injection tests:

1. prove USB ownership/DMA idle and the Nyx payload-chainloader inactive, then
   retire the RAM disk before writing runtime/kernel/initramfs addresses;
2. mount SD, read/close/hash all three fixed assets, and checked-unmount SD;
3. checked-quiesce RAM disk, SD, eMMC and USB again;
4. only then zero the 80 MiB guest at `0xe5000000`, which aliases
   `SDMMC_ALT_DMA_BUFFER`;
5. clear the mailbox, publish fixed inputs, require STOP word zero, and run a
   checked full cache clean/invalidate;
6. checked-start CPU0, poll only the aligned STOP line using addressed
   `INVALID_LINE`, and enforce an absolute ten-minute deadline;
7. after every successful start, checked-stop CPU0 before any snapshot;
8. checked-invalidate, copy 137 words, hash them, and apply the independent
   exact content verifier.

Any post-mount pre-power failure attempts checked SD unmount and never reaches
CPU start. An uncertain aggregate storage retirement, cache, unmount or CPU
cleanup enters a read-only quarantine and requires a manual PicoFly reset. A
clean timeout still performs checked stop and final invalidation, making its
non-PASS snapshot available for diagnosis.

An uncertain addressed STOP-line poll still forces checked CPU stop followed
by whole-cache final invalidation. It remains quarantined and publishes no
snapshot; a final-invalidation failure supersedes the earlier poll result.

The 100 ms STOP cadence permits at most about 6,000 addressed transactions.
The deadline is roughly 58 times the measured 10.26 s exact qemu-aarch64 run
for 542,408 retired x86-64 instructions and 10,541 runner calls.

## Host evidence

The profile14 management operations are separate from profile7. The host
requires `STATUS -> READ(120) -> READ(17) -> STATUS`, rejects any status change,
checks the snapshot SHA-256, and independently verifies the report, fixed
inputs, runtime telemetry and STOP word. `lifecycle_pass` is true only for a
complete checked start/STOP/stop/invalidate sequence with exact content.

The standalone caller build intentionally has a fail-closed weak asset-ready
gate. The fixed-ID asset stager supplies the strong current-boot predicate;
the caller still rereads and rehashes every asset before CPU power changes.

## State-driven A/B deployment

Hardware deployment is driven only by a fresh authenticated `ab-status`, not
by the exit status of the preceding mutation. A valid reload ACK may be
followed immediately by USB disappearance; the host marks that disconnect as
expected and the next reload is not issued until the new A/B state has been
observed. The `activate` command performs a read-only A/B preflight, requires
the exact target-slot receipt, and then proves the durable transition with a
second `ab-status`. A missing or incoherent mutation receipt poisons the
current host generation and is never replayed automatically.

For the authorized A-trial/B-confirmed sequence, activation must leave B
confirmed and running, arm A with two attempts, advance the journal once and
preserve B's exact digest. The subsequent candidate boot must report A
running with one attempt remaining. A is never confirmed. `probe` is not used
for reconnect polling because it sends the mutating generic `MA_ABORT`;
polling after START uses only `linux-direct14-status` until the bounded target
deadline plus reconnect margin expires.
