# R68m2 - adopt an already powered private controller

Baseline R68m1 0b2969ee. Classify initial resource snapshots as
invalid, shared-reset blocked, cold, parked, or other. Parked means
power already on, both private clocks off, all private resets
asserted, shared resets clear. With the same five independent
caller proofs as before, the modeled transaction may acquire AFI
and PEX clocks without acquiring the existing power domain.
Rollback and release relinquish only resources acquired by this
session; the originally powered domain stays on. Existing binding
and uncertain-state rules are unchanged. The BDK primitive mapping
already supports these exact private clock transitions unchanged.

Host and AArch64/QEMU each pass 4096 initial states, 32 proof masks,
130 cold round trips, 41 faults, 14 provider substitutions and
149 additional parked/classification cases. BDK regression:
32768 action cases, 8192 evidence cases and 26 failure injections.
57 UI/MEAPI tests pass. Nyx ARM 538861 bytes, SHA256
c1f6eb0f06556e26ca91c29b9c5b53b9c791c5520fdd9fd02d3b97d71190a102
identical to installed R14b. Existing unused-function and RWX warnings.

Fresh Hoag evidence via MEAPI: flags=185, chip=2, board=3,
clamp_raw=19969, PLLE base=234913026, misc=25088, aux=100671600.
The actual state remains PR_START_SHARED_RESET, not parked (57).
The model denies this state without issuing any apply command.
No production power transaction caller, no shared reset writes,
no physical link training, no new firmware activation.
Next qualify board-specific shared resources, supplies, isolation,
reference clock and recovery before enabling a hardware provider.
