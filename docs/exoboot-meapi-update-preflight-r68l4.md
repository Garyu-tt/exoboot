# R68l4 - read-only update preflight

Physical USB baseline: Exoboot Remote is enumerated and two independent
MEAPI HELLO sessions completed both read-only requests (four ACKs).
This confirms the cable transport, not the running revision or the
authenticated update route. The current authorized host key path was
not available in the known USB host kit or startup configuration.
No key material was inspected or changed. No attempt to activate.

R37 source 59d322e3 collapses candidate read/hash, active image stat,
backup-slot scan and rename errors into one denial. The old physical
activation failure cannot be diagnosed from that denial alone.
Missing/invalid fallback directory is one possible cause, not an
observed fault. Existing R42 tracked-boot guard is preserved.

R68l4 introduces MA_UPDATE_PREFLIGHT (0x20b) with a 32-byte candidate
SHA256 in the existing authenticated management request. It shares
the same verification path as activation: tracked manifest check,
candidate validation and digest, active image validation and digest,
fallback directory type check, bounded scan for first available
backup slot. No rename, create, unlink, reboot or profile change is
performed by preflight. A temporary SD mount may be needed.
Success returns status OK, A=0, B=slot (0..99); failure uses existing
ACT_* codes. The slot is not reserved and the subsequent activation
must repeat checks. FAT power-loss safety is not proven.
Legacy firmware cannot answer this new opcode.

Host command:
tools/exoboot/meapi_admin.py --vid 0x1209 --pid 1
--key <existing-provisioned-key-file> update-preflight <sha256>
Requires a matching already-staged candidate on supporting firmware.
The command never initiates staging or activation.

Acceptance: 10201 slot/failure combinations and nine existing
promotion fault scenarios on host and AArch64/QEMU; 200 simulated
link sessions per target; Python admin 6 tests PASS. Native Nyx
529105 bytes (+288), profile tag 0x4e, GCTC magic validated.
SHA256 8884e061c2310a9075974d8d7123fbac173763e0d5823993096650085788f777.
Existing compiler/linker warnings remain.
No firmware installation, live PCIe sample, SD/NAND write or change
to Safe R44. The next hardware step requires the provisioned key
path and a verified recovery/installation route for legacy firmware.
