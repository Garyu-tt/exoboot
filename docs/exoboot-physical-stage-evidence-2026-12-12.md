# Physical A/B evidence and recovery gate, 2026-12-12

This is an evidence record for [P0 #7](https://github.com/Garyu-tt/exoboot/issues/7), not a deployment or test procedure.

| Gate | Evidence | Status |
| --- | --- | --- |
| Running baseline | The Hoag/T210B01 answered read-only checks on R106 in slot B. After the controlled trial, B was again confirmed/running at sequence 13. | Observed on the board |
| Inactive slot A write | The operator verified two earlier stock readbacks, then verified the separate lab Nyx readback before the controlled trial. | Observed on the board |
| Controlled trial and rollback | The lab build booted twice in A without confirmation. The following reset returned to B with no trial. MEAPI returned after every reset. | Observed on the board |
| Independent recovery before USB enumeration | R106 has no qualified independent watchdog, reset, or power path. The R110 guard has no physical timer provider. | Not qualified |
| Pre-OS Skrillex EFI diagnostic | R227 ran a pinned x86-64 EFI application on physical A57; the owner recorded all 87 mailbox words. | Observed on the board |
| GRUB menu and Arch boot | R227 uses a different EFI application and stops before boot. | Not run |

[Read-only board receipt](https://github.com/Garyu-tt/exoboot/pull/204#issuecomment-7658950690) · [Inactive-slot write and readback receipt](https://github.com/Garyu-tt/exoboot/pull/204#issuecomment-7659028458) · [R110 watchdog contract](exoboot-nyx-ab-watchdog-r110.md)

The first staged file was 603,405 bytes, SHA-256 `288e10b09a18a751ea0c7f0ee8450be3ad1d9e88c390444f7a613ef6f9c968f0`. Its digest matches both the [CI build of the staged revision](https://github.com/Garyu-tt/exoboot/actions/runs/49020341831) and the [CI build of master `7ace168`](https://github.com/Garyu-tt/exoboot/actions/runs/49021991603). This confirms identity of that one binary, not proof the binary was executed.

## Later inactive-slot write (21:06 UTC)

In the [owner's second readback receipt](https://github.com/Garyu-tt/exoboot/issues/205#issuecomment-7659853765), slot A then contained the newer Nyx from merged Exoboot `2f8c178c964f57c8ea4d42b9ff19533cdc017a7f`: 605,149 bytes, SHA-256 `7a2d5fa91e9fa536943401a3cd9bc94d6ca89806684c9e97e3759372cffba950`. The [exact master CI artifact](https://github.com/Garyu-tt/exoboot/actions/runs/49025924419#artifacts) matches both its size and digest. The new receipt supersedes the earlier contents of slot A, not the earlier observation.

At that stage the journal reported sequence 9, confirmed/running B, no trial, and zero attempts; preflight for A reported `activated=false`. That receipt did not show execution of the candidate or qualify independent recovery.

## Controlled physical rollback (owner receipt, 22:09 UTC)

The [owner's #210 receipt](https://github.com/Garyu-tt/exoboot/pull/210#issuecomment-7660875039) records a separate lab Nyx image: 603,933 bytes, SHA-256 `960dbb5ecce312e660f63ca34ccdb2b9300f04f520861bd012d9b903a9ce6b8f`. The owner verified the inactive A readback and observed sequences 11 and 12 running A without confirmation, then sequence 13 running and confirmed in B with no trial. The confirmed slot never changed. No NAND or eFuse access was reported.

This qualifies controlled A/B rollback **with MEAPI available**. MEAPI re-enumerated after each reset; no independent watchdog was armed and `hardware_recovery_verified=false`. It does not qualify recovery from a hang before USB enumeration. [Blocker #205](https://github.com/Garyu-tt/exoboot/issues/205) remains open. This rollback receipt is separate from the R227 execution receipt below.

## Physical R227 execution (owner receipt, 22:28 UTC)

The [owner's R227 receipt](https://github.com/Garyu-tt/exoboot/pull/212#issuecomment-7661149254) records the same lab Nyx digest above, running in trial A with B still confirmed (sequence 15, one attempt remaining). The exact host verifier was Exoboot `5d68fabb726cda2d8da54af3b7212518412614b7`. The receipt records the SD preflight for the pinned A57 input and EFI application, the probe reply, and all 87 mailbox words.

All 33 words in the [firmware predicate](https://github.com/Garyu-tt/exoboot/blob/5d68fabb726cda2d8da54af3b7212518412614b7/nyx/nyx_gui/frontend/gui.c#L3469-L3483) match the recorded values. The probe completion word matches mailbox word 0; the trace records 384 dispatches and no exception. The fixture was systemd-boot 262.2, and the firmware describes the expected stop as missing ConOut Mode. This is physical A57/Skrillex execution of a pinned x86-64 EFI application, not a completed boot, a GRUB menu, or an Arch Linux result.

The owner observed authenticated MEAPI return after the diagnostic and re-read the unchanged A/B state. A remained a trial; B remained confirmed. No independent pre-USB recovery was exercised.

## Host-only follow-up: reading ConOut.Mode

[Merged test #214](https://github.com/Garyu-tt/exoboot/pull/214) makes the synthetic composed EFI guest read the Mode object through its guest system table. The [exact hosted preview](https://github.com/Garyu-tt/exoboot/actions/runs/49035390186/job/150828893358) completed 172 guest instructions and 13 EFI calls in both x86 reference and ARM64/QEMU native runs. The change affects only the host test fixture. It is not an R227 firmware change and does not establish that the physical trial has progressed past the recorded stop.

**Unattended trial: NO-GO.** Before changing this status, qualify a recovery path independent of USB enumeration and the trial binary. Record separately the exact artifact and board, a controlled return to the known-good confirmed slot, and the confirmed/running result. A model timeout, successful staging, controlled rollback with MEAPI available, or a host/QEMU run cannot close this gate.
