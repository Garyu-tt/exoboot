# Shared Skrillex × Exoboot × Exodus queue

Updated 18 December 2026, Europe/Kyiv. Proshka is coordinator and sole physical
USB operator. This is the current queue; older chat plans are historical context.
Record an exact source, input hashes, command, result and acceptance boundary
when completing a task. Preserve every failed attempt and rollback baseline.

| ID | Priority / state | Owner | Next action and acceptance |
| --- | --- | --- | --- |
| P1-001 | P0 / completed, guest not accepted | stock-guest worker | Full original Ubuntu software-scanout run stopped naturally at unsupported F3 after 1,876,976,031 instructions; zero GPU commands/frames. Preserve final evidence. Next fresh run uses opt-in code fingerprint for exact live instruction attribution. |
| P1-002 | P0 / transport accepted | NCM worker + coordinator | Native ConfigFS recovery and fresh retention passed; direct Windows UsbNcm data path failed with `Wrong NDP SIGN`. USBIP attempts01/02 both restored USB/ACM after distinct failures. Fresh attempt03 retained at 15:15:57 UTC with unchanged boot, serial proof and exact 59,283-byte transfer. Keep the sole WSL capture11; only coordinator may change transport. |
| P1-003 | P0 / preparing delivery | coordinator | Deliver original kernel/initrd plus verified 682,305,938-byte compressed base through the retained channel to fresh RAM paths. Apply prestage/poststage admission to fresh MemFree/CmaFree, full 1536-MiB guest, 256-MiB COW cap, runtime/backend/GPU/host reserves. Input transfer and physical S31 launch remain unaccepted until actual receipts exist. A-slot/common IPL/SD stay the rollback baseline. |
| P1-004 | P0 / ARM64 build qualified; physical preflight pending | native-runtime worker | Complete NVIDIA-presenter runtime from `0b1b649646da9191bdf2c2de7f8fe2d292a6abc6` is 523,488 bytes, SHA256 `aaea0e278d9a0051f34393722477a5fe429474f16373927cddeb060a650786c7`. The packet preserves 196 checked records, component gates and original full-disk digest. Qualify the exact delivered binary on Switch before S31. |
| P1-005 | P0 / F3 attribution pending | compatibility worker | Compare an actual stopped executable fingerprint with unchanged guest ELF bytes, then qualify the minimal translator/device correction with before/after and architecture controls. A static F3 candidate is not live attribution. Do not modify guest packages to bypass the stop. |
| P1-006 | P1 / pending | graphics worker | Verify guest desktop composition and actual frames; then qualify original Mesa/virtio-gpu rendering through the native VirGL/NVIDIA presenter. Keep driver, rendering, presentation and KDE acceptance distinct. |
| P1-007 | P1 / diagnostic correction qualified; later runtime pending | native-runtime worker | [Presenter counter correction](P1-PRESENTER-COUNTERS-20261218.md) preserves total frames and distinguishes resource/cursor/clear callbacks. The original zero-command cleanup defect is reproduced; corrected callbacks, ASan/UBSan and two AArch64 production objects pass. Export/qualify a fresh native-source pin before a later full rebuild; current S31 remains frozen. Resource presentation alone does not accept guest rendering or KDE. |
| EXO-CPU-1 | P1 / component qualified | cache worker | Prefix validation passes direct/2way native parity, warm PTE-alias and mutation controls. Measure the integrated physical runtime; component QEMU speedup is not a boot-speed claim. |
| EXO-CPU-2 | P1 / pending measurements | performance worker | Use per-stage runtime statistics to identify next dominant translation/page-walk/device cost. Compare equal guest work and state before making another optimization. |
| EXO-CPU-3 | P2 / research and design | architecture worker | Prototype off-thread translation with immutable code snapshots and version-checked publication. Audit per-vCPU state/cache ownership before guest SMP. Preserve precise exceptions, x86 ordering, atomics, MMIO and interrupt boundaries. |
| EXO-WIN-1 | P2 / queued | compatibility worker | Continue Windows execution support under the same unchanged-guest principle after the current Linux boot blockers; no Windows boot acceptance is asserted. |

## Current source and evidence

- [Skrillex PR #1704](https://github.com/Garyu-tt/skrillex/pull/1704): remote `ca50e42cce43be5c353cd2c5b7d26c8f42e0abfc`, exact local `1dc6acf...` tree `bc814da3ccf892b46fa3b0ec1f425bf96f076f81`; cache/SHUFPD, executable fingerprint, compressed/COW + early release, and completed hosted F3 evidence.
- [Exoboot PR #289](https://github.com/Garyu-tt/exoboot/pull/289): remote `c703e038a13bc08d3b1ed602b028b7635163dc88`, exact tree `aaa4c92022653512ea9846e7fce0d7e29572671f`; final NCM ConfigFS ownership and sealed legacy recovery. Integrated as local `541d1e1`.
- [Physical transport packet](evidence/p1-native-ncm-physical-20261218/): failed initial NCM guard, successful legacy recovery/fresh retention, two USBIP failures with actual recovery, and retained attempt03. Independent controls and saved-file verification are under `usbipd-review/`.
- [Memory admission](../tools/p1/native-memory-admission.md): local `ca1a382`, 26 offline controls; target BusyBox and fresh hardware memory remain explicit gates.
- [Complete compressed ARM64 runtime](evidence/p1-integrated-native-runtime-compressed-proshka-20261218/): exact addon/binary/manifests, preserved initial fixture-location failure and successful final qualification; physical execution remains separate.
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
