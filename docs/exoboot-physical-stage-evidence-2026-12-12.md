# Physical A/B evidence and recovery gate, 2026-12-12

This is an evidence record for [P0 #7](https://github.com/Garyu-tt/exoboot/issues/7), not a deployment or test procedure.

| Gate | Evidence | Status |
| --- | --- | --- |
| Running baseline | The Hoag/T210B01 answered read-only checks on R106, confirmed/running in slot B. | Observed on the board |
| Inactive slot A write | The operator verified two successive `nyx.bin` readbacks. The later image, from Exoboot `2f8c178`, is the current staged payload. | Observed on the board |
| Activated trial | After staging: B still confirmed/running, sequence 9, no trial, zero attempts; preflight returned `activated=false`. | Not run |
| Independent recovery before USB enumeration | R106 has no qualified independent watchdog, reset, or power path. The R110 guard has no physical timer provider. | Not qualified |
| Pre-OS Skrillex, GRUB menu, Arch boot | Host and build receipts do not show any of these on the board. | Not run |

[Read-only board receipt](https://github.com/Garyu-tt/exoboot/pull/204#issuecomment-7658950690) · [Inactive-slot write and readback receipt](https://github.com/Garyu-tt/exoboot/pull/204#issuecomment-7659028458) · [R110 watchdog contract](exoboot-nyx-ab-watchdog-r110.md)

The first staged file was 603,405 bytes, SHA-256 `288e10b09a18a751ea0c7f0ee8450be3ad1d9e88c390444f7a613ef6f9c968f0`. Its digest matches both the [CI build of the staged revision](https://github.com/Garyu-tt/exoboot/actions/runs/49020341831) and the [CI build of master `7ace168`](https://github.com/Garyu-tt/exoboot/actions/runs/49021991603). This confirms identity of that one binary, not proof the binary was executed.

## Later inactive-slot write (21:06 UTC)

In the [owner's second readback receipt](https://github.com/Garyu-tt/exoboot/issues/205#issuecomment-7659853765), slot A contains the newer Nyx from merged Exoboot `2f8c178c964f57c8ea4d42b9ff19533cdc017a7f`: 605,149 bytes, SHA-256 `7a2d5fa91e9fa536943401a3cd9bc94d6ca89806684c9e97e3759372cffba950`. The [exact master CI artifact](https://github.com/Garyu-tt/exoboot/actions/runs/49025924419#artifacts) matches both its size and digest. The new receipt supersedes the earlier contents of slot A, not the earlier observation.

The journal still reports sequence 9, confirmed/running B, no trial, and zero attempts; preflight for A reports `activated=false`. No activation, reload, reboot, or power command was reported. The new readback does not show execution of the candidate or qualify independent recovery.

**Unattended trial: NO-GO.** Before changing this status, qualify a recovery path independent of USB enumeration and the trial binary. Record separately the exact artifact and board, a controlled return to the known-good confirmed slot, and the confirmed/running result. A model timeout, a successful stage, or a host/QEMU run cannot close this gate.
