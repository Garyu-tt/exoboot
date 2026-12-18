# Shared Skrillex × Exoboot × Exodus queue

Updated 18 December 2026, Europe/Kyiv. Proshka is coordinator and sole physical
USB operator. This is the current queue; older chat plans are historical context.
Record an exact source, input hashes, command, result and acceptance boundary
when completing a task. Preserve every failed attempt and rollback baseline.

| ID | Priority / state | Owner | Next action and acceptance |
| --- | --- | --- | --- |
| P1-001 | P0 / fingerprint run completed; RDSSP follow-up running | stock-guest worker | Fresh fingerprint run stopped naturally at F3 after 1,862,758,333 instructions. Its full 15-byte hash uniquely matches original initrd ld.so RDSSPQ at 0x26053 within 45 ELFs/2,241 candidate windows. Original disk unchanged; zero GPU commands/frames. Fresh f393 hosted run started 15:47:02 UTC; await actual outcome. |
| P1-002 | P0 / transport accepted | NCM worker + coordinator | Native ConfigFS recovery and fresh retention passed; direct Windows UsbNcm data path failed with `Wrong NDP SIGN`. USBIP attempts01/02 both restored USB/ACM after distinct failures. Fresh attempt03 retained at 15:15:57 UTC with unchanged boot, serial proof and exact 59,283-byte transfer. Keep the sole WSL capture11; only coordinator may change transport. |
| P1-003 | P0 / physical S31 running; start evidence verified | coordinator | Actual start 15:49:57 UTC, unchanged boot, runner 14550/starttime 6181371. Immutable archive 7c7edc73... verifies 35 files, source/argv/PID and final poststage +8,552,448 bytes. Snapshot 15:53:16–15:53:44 last prints 176,239,246 instructions / 21,518 calls; no final stop/frame. Observe bounded run and export actual outcome; preserve A-slot/common IPL/SD. No desktop acceptance yet. |
| P1-004 | P0 / full build and physical mini-preflight qualified | native-runtime worker | Final native v3 from f393c246/a3a379 completed 69 command gates; addon c920d716..., binary 1c4a1519..., manifest e5761466.... Device delivery and all 23 checksum entries pass. Synthetic 64-MiB test raw 3/retired 8/calls 1 opens NVIDIA contexts; resource 0 cleanup frame with zero guest commands does not establish guest graphics. Previous 0b package remains intact. |
| P1-005 | P0 / disabled-CET RDSSP integrated; stopped-window attributed | compatibility worker | Live 15-byte fingerprint 6b142b61...d4b358 matches original initrd ld.so+0x26053 RDSSPQ. Source f393 preserves flags/full register under enforced CET-disabled profile; original guest packages remain unchanged. Observe the fresh hosted/physical run for the next actual blocker; no rootfs-wide uniqueness or desktop result inferred. |
| P1-006 | P1 / pending | graphics worker | Verify guest desktop composition and actual frames; then qualify original Mesa/virtio-gpu rendering through the native VirGL/NVIDIA presenter. Keep driver, rendering, presentation and KDE acceptance distinct. |
| P1-007 | P1 / full ARM64 v4 qualified; physical qualification pending | native-runtime worker | [Draft PR #291](https://github.com/Garyu-tt/exoboot/pull/291) and the [presenter counter contract](P1-PRESENTER-COUNTERS-20261218.md) distinguish resource/cursor/clear while preserving legacy totals. All seven native inputs match immutable e7a5e13 / tree 40b63; explicit archive 3f1f7c7b passes 34 controls and independent review. Full v4 rebuild of all consumers with unchanged Skr f393 passes 69 gates: addon 669e55ad..., binary c8ecd6e9..., manifest 95b79cef.... Later bounded physical NVIDIA qualification is pending; current S31/v3 stays frozen. Resource presentation alone does not accept guest rendering or KDE. |
| EXO-CPU-1 | P1 / component qualified | cache worker | Prefix validation passes direct/2way native parity, warm PTE-alias and mutation controls. Measure the integrated physical runtime; component QEMU speedup is not a boot-speed claim. |
| EXO-CPU-2 | P1 / pending measurements | performance worker | Use per-stage runtime statistics to identify next dominant translation/page-walk/device cost. Compare equal guest work and state before making another optimization. |
| EXO-CPU-3 | P2 / research and design | architecture worker | Prototype off-thread translation with immutable code snapshots and version-checked publication. Audit per-vCPU state/cache ownership before guest SMP. Preserve precise exceptions, x86 ordering, atomics, MMIO and interrupt boundaries. |
| EXO-WIN-1 | P2 / queued | compatibility worker | Continue Windows execution support under the same unchanged-guest principle after the current Linux boot blockers; no Windows boot acceptance is asserted. |

## Current source and evidence

- [Skrillex PR #1704](https://github.com/Garyu-tt/skrillex/pull/1704): remote `6dba7266aadb782a97ff2f71030f100a8fd7b156`, exact local `f393c2468a791dbaf3c8d740eebcc2539623e246`, tree `a3a37993b2203f63f440b75341591e6fed73adf5`; prior full continuation plus disabled-CET RDSSP.
- [Exoboot PR #290](https://github.com/Garyu-tt/exoboot/pull/290): remote `aa8fd8d1f97f6427dee7ccda79ad61b28df6982b`, exact local `4c99fd21ca356a40485fff0207adf904e5f227c1`, tree `f8e76e4a988da76b15e0e282b9cb046ab02d951a`; preceding complete transport, memory gate and 0b native runtime packet. Later S31 staging/launcher work is separate.
- [Exoboot PR #289](https://github.com/Garyu-tt/exoboot/pull/289): remote `c703e038a13bc08d3b1ed602b028b7635163dc88`, exact tree `aaa4c92022653512ea9846e7fce0d7e29572671f`; final NCM ConfigFS ownership and sealed legacy recovery. Integrated as local `541d1e1`.
- [Physical transport packet](evidence/p1-native-ncm-physical-20261218/): failed initial NCM guard, successful legacy recovery/fresh retention, two USBIP failures with actual recovery, and retained attempt03. Independent controls and saved-file verification are under `usbipd-review/`.
- [Memory admission](../tools/p1/native-memory-admission.md): local `ca1a382`, 26 offline controls. Actual target BusyBox prestage now recorded; fresh poststage admission remains required.
- [Physical S31 packet](evidence/p1-stock-compressed-s31-20261218/): verified staging, native mini-preflight, independent launcher review and immutable actual-start archive. The bounded guest run remains active at the latest snapshot; no final desktop result.
- [Complete compressed ARM64 runtime](evidence/p1-integrated-native-runtime-compressed-proshka-20261218/): exact addon/binary/manifests, preserved initial fixture-location failure and successful final qualification; physical execution remains separate.
- [Final RDSSP ARM64 runtime](evidence/p1-integrated-native-runtime-rdssp-proshka-20261218/): 156 preserved records and 69 command gates, source f393/a3a, exact delivered addon/binary/checksum pins. Build and physical preflight scopes stay separate.
- [Presenter v4 ARM64 runtime](evidence/p1-native-presenter-runtime-v4-20261218/README.md): immutable seven-file native export, 34 archive controls, independent source review, complete 69-gate rebuild and 165 byte-verified raw records. Physical qualification of the new counter fields remains pending; S31 keeps v3.
- [Actual F3 fingerprint](evidence/p1-stock-ubuntu-hosted-20261218/fingerprint-final-01/): original-image result and exact live-to-static executable-window attribution; full source packet remains in Skrillex.
- [Current checkpoint](P1-CONTINUATION-20261218.md): final S30 and both hosted Ubuntu outcomes, exact source/input hashes, retained transport and next S31 conditions.
- Accepted S27 remains the rollback configuration described in [its handoff](P0-PHYSICAL-SHELL-20261218-HANDOFF.md).

## Coordination rules

Use separate branches/worktrees and respect the current reservation. All
workers may inspect source and receipts; only the coordinator issues physical
USB commands. Do not start a guest during an unconfirmed gadget transaction.
Inspect live process identity before stopping or reusing a run. Keep source
review, host/QEMU tests, real ARM64 execution and physical Switch acceptance
labelled separately. Add current receipt links and a concrete next step before
ending a run or handing over a chat.
