# Physical A/B evidence and recovery gate, 2026-12-12

This is an evidence record for [P0 #7](https://github.com/Garyu-tt/exoboot/issues/7), not a deployment or test procedure.

| Gate | Evidence | Status |
| --- | --- | --- |
| Running baseline | The Hoag/T210B01 answered read-only checks on R106, confirmed/running in slot B. | Observed on the board |
| Inactive slot A write | The operator staged `nyx.bin` from Exoboot `14a184ae625c0136d2bfc0ef2b7d510f841761c8` once and verified its readback. | Observed on the board |
| Activated trial | After staging: B still confirmed/running, sequence 9, no trial, zero attempts; preflight returned `activated=false`. | Not run |
| Independent recovery before USB enumeration | R106 has no qualified independent watchdog, reset, or power path. The R110 guard has no physical timer provider. | Not qualified |
| Pre-OS Skrillex, GRUB menu, Arch boot | Host and build receipts do not show any of these on the board. | Not run |

[Read-only board receipt](https://github.com/Garyu-tt/exoboot/pull/204#issuecomment-7658950690) · [Inactive-slot write and readback receipt](https://github.com/Garyu-tt/exoboot/pull/204#issuecomment-7659028458) · [R110 watchdog contract](exoboot-nyx-ab-watchdog-r110.md)

The staged file is 603,405 bytes, SHA-256 `288e10b09a18a751ea0c7f0ee8450be3ad1d9e88c390444f7a613ef6f9c968f0`. Its digest matches both the [CI build of the staged revision](https://github.com/Garyu-tt/exoboot/actions/runs/49020341831) and the [CI build of master `7ace168`](https://github.com/Garyu-tt/exoboot/actions/runs/49021991603). This confirms identity of that one binary, not a deployment of the later master. There is no evidence-based reason to repeat staging of this unchanged file.

**Unattended trial: NO-GO.** Before changing this status, qualify a recovery path independent of USB enumeration and the trial binary. Record separately the exact artifact and board, a controlled return to the known-good confirmed slot, and the confirmed/running result. A model timeout, a successful stage, or a host/QEMU run cannot close this gate.
