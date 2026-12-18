# Shared Skrillex × Exoboot × Exodus queue

Updated 18 December 2026, Europe/Kyiv. Proshka is coordinator and sole physical
USB operator. This is the current queue; older chat plans are historical context.
Record an exact source, input hashes, command, result and acceptance boundary
when completing a task. Preserve every failed attempt and rollback baseline.

| ID | Priority / state | Owner | Next action and acceptance |
| --- | --- | --- | --- |
| P1-001 | P0 / original hosted guest reached /init then panicked; expanded trial active | stock-guest worker | Original f393 kernel reached Run /init as init process at guest299.168508; stock libc refused CPU ISA level, then init exited127 and kernel panicked. Both W+X checks completed PASS, excluding an infinite checkwx loop in this run. Preserve final evidence/termination scope. Expanded-initrd run started16:40:54UTC independently; continue its bounded result. |
| P1-002 | P0 / transport accepted | NCM worker + coordinator | Native ConfigFS recovery and fresh retention passed; direct Windows UsbNcm data path failed with `Wrong NDP SIGN`. USBIP attempts01/02 both restored USB/ACM after distinct failures. Fresh attempt03 retained at 15:15:57 UTC with unchanged boot, serial proof and exact 59,283-byte transfer. Keep the sole WSL capture11; only coordinator may change transport. |
| P1-003 | P0 / physical S31 running; vda discovered | coordinator | Actual start 15:49:57 UTC, unchanged boot, runner 14550/starttime 6181371. Seven verified serial slices through 16:48:29 UTC show 1,894,732,275 instructions / 233,222 calls, standard virtio_blk registration of vda (3 GiB) and release of the original initrd buffer. Zero accounting/overflow flags; no final result at that probe. Preserve running v3, A-slot/common IPL/SD and sole capture11; export the eventual bounded outcome. |
| P1-004 | P0 / full build and physical mini-preflight qualified | native-runtime worker | Final native v3 from f393c246/a3a379 completed 69 command gates; addon c920d716..., binary 1c4a1519..., manifest e5761466.... Device delivery and all 23 checksum entries pass. Synthetic 64-MiB test raw 3/retired 8/calls 1 opens NVIDIA contexts; resource 0 cleanup frame with zero guest commands does not establish guest graphics. Previous 0b package remains intact. |
| P1-005 | P0 / RDSSP fixed; CPU baseline contract is the next blocker | compatibility worker + independent CPU reviewer | Do not patch glibc or bypass its ISA check. Determine exact GNU_PROPERTY requirement and effective CPUID profile, then compare every required feature with implemented instruction/state/fault semantics. Add only supported capabilities; implement and qualify missing semantics before claiming a complete x86 CPU level. |
| P1-006 | P1 / pending | graphics worker | Verify guest desktop composition and actual frames; then qualify original Mesa/virtio-gpu rendering through the native VirGL/NVIDIA presenter. Keep driver, rendering, presentation and KDE acceptance distinct. |
| P1-007 | P1 / v4 fully qualified; draft PR #291 | native-runtime worker | Successful resource/cursor/clear counters retain legacy totals. Exact Git-source export and 34 controls pass; full v4 ARM64 build has 69 gates/165 records and independent review. Binary c8ecd6e9..., addon 669e55ad..., published ac6808d8...; current S31 still runs v3. Physical use of the new presenter remains a separate acceptance step. |
| P1-008 | P1 / stock initramfs preparation qualified; hosted trial active | coordinator + stock-guest worker | Draft Skrillex #1707, exact tree65856760..., preserves both original CPIO archives while expanding gzip on the host. Output 38,792,704 bytes/fa861607...; independent GNU gzip equality, FIFO before/after, 31 packaging controls and CI pass. Expanded hosted plan ed369fbe... started 16:40:54 UTC. No physical deployment: recalculate file/staging memory and preserve original compressed input before any later trial. |
| EXO-CPU-1 | P1 / component qualified | cache worker | Prefix validation passes direct/2way native parity, warm PTE-alias and mutation controls. Measure the integrated physical runtime; component QEMU speedup is not a boot-speed claim. |
| EXO-CPU-2 | P1 / diagnostics published in Draft Skrillex #1708 | performance worker | Exact source e64f4d0/treeebab3449, remote18739fc8. The 22 ARM gates, direct/2way x off/on controls and default object byte equality pass. Pilot builder options are separate; defer expensive full candidate builds until the CPU-baseline blocker has a new qualified freeze. Current S31 remains unchanged. |
| EXO-CPU-3 | P2 / research and design | architecture worker | Prototype off-thread translation with immutable code snapshots and version-checked publication. Audit per-vCPU state/cache ownership before guest SMP. Preserve precise exceptions, x86 ordering, atomics, MMIO and interrupt boundaries. |
| EXO-WIN-1 | P2 / queued | compatibility worker | Continue Windows execution support under the same unchanged-guest principle after the current Linux boot blockers; no Windows boot acceptance is asserted. |

## Current source and evidence

- [Skrillex PR #1704](https://github.com/Garyu-tt/skrillex/pull/1704): recorded publication `0c4bb649dd26bc5c34661dec0ce5676c97815833`, exact local `11ff2789a3de2b0d5e6879904b6bf4c16d01f2fd`, tree `8e99c22573de8d327d2b7d765aedf4ffd5e84925`. Later evidence commits retain frozen runtime source f393/a3a379; do not substitute a newer documentation head for a run source pin.
- [Exoboot PR #290](https://github.com/Garyu-tt/exoboot/pull/290): preceding published checkpoint `0a7e9dabbc2f118b2863a9c3edc5f882cf856f36`, exact local `2792e13b9794992e207f9dfe5fad27d3788150ff`, tree `352347670d0a4d09100b8649fbc0a2273964e8e9`. Includes the complete physical S31 start, launcher qualification and v3 receipts. This later progress checkpoint does not change the live runtime.
- [Presenter/runtime PR #291](https://github.com/Garyu-tt/exoboot/pull/291): remote `ac6808d87c5fd692b68703b84102ab034408c856`, exact local `29621fa2b6e673ac6200c53d781f2d97e68022e5`, tree `9552c18f6526b9c6fba757edfeab85ef11231103`. New v4 is fully built but not physically executed.
- [Stock initramfs PR #1707](https://github.com/Garyu-tt/skrillex/pull/1707): remote `8de4ee9fe53e82eb55c6a923fbd447e64264e5e3`, exact local `6b8c23a80218f0559d99e796521babfdd520e39e`, tree `6585676051003a43cdda522052869113c94ea075`. Packaging/factory CI pass; boot acceptance remains separate.
- [Fixed-cache diagnostics PR #1708](https://github.com/Garyu-tt/skrillex/pull/1708): remote `18739fc8e9c2cd0acc86c1a1a177d2d647727bc5`, exact local `e64f4d0c74ff50f12ddc5a46d696ea9ac331fe2a`, tree `ebab344958f34b7d10a5e95933355022b70e8ec9`. Factory CI passes. Default production objects remain identical; optional counters do not establish a performance win.
- [Physical S31 later progress](evidence/p1-stock-compressed-s31-20261218/progress-01/): continuous capture offsets 38496..54025, same runner identity in four slices, 3 GiB vda registration, zero accounting faults. The verifier distinguishes intermediate slice budgets from final stops.
- [Physical initramfs-release observation](evidence/p1-stock-compressed-s31-20261218/progress-02/): receive offsets 54025..61367, same native PID/starttime, original kernel frees 19,200 KiB initrd. No completed root mount, desktop or guest rendering claim.
- [Exoboot PR #289](https://github.com/Garyu-tt/exoboot/pull/289): remote `c703e038a13bc08d3b1ed602b028b7635163dc88`, exact tree `aaa4c92022653512ea9846e7fce0d7e29572671f`; final NCM ConfigFS ownership and sealed legacy recovery. Integrated as local `541d1e1`.
- [Physical transport packet](evidence/p1-native-ncm-physical-20261218/): failed initial NCM guard, successful legacy recovery/fresh retention, two USBIP failures with actual recovery, and retained attempt03. Independent controls and saved-file verification are under `usbipd-review/`.
- [Memory admission](../tools/p1/native-memory-admission.md): local `ca1a382`, 26 offline controls. Actual target BusyBox prestage now recorded; fresh poststage admission remains required.
- [Physical S31 packet](evidence/p1-stock-compressed-s31-20261218/): verified staging, native mini-preflight, independent launcher review and immutable actual-start archive. The bounded guest run remains active at the latest snapshot; no final desktop result.
- [Complete compressed ARM64 runtime](evidence/p1-integrated-native-runtime-compressed-proshka-20261218/): exact addon/binary/manifests, preserved initial fixture-location failure and successful final qualification; physical execution remains separate.
- [Final RDSSP ARM64 runtime](evidence/p1-integrated-native-runtime-rdssp-proshka-20261218/): 156 preserved records and 69 command gates, source f393/a3a, exact delivered addon/binary/checksum pins. Build and physical preflight scopes stay separate.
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
