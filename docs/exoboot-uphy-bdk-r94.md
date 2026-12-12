# R94 - combined UPHY transaction and experimental BDK provider

Parent 664d0088. Combine R91 calibration, R92 lane preparation and R93
CAR handoff in one synchronous single-use ub_initialize transaction.
Freeze callback tables, use one context and readiness callback, and
check idle PLL/calibration/CAR before any lane write. Retain the phase
and result of the first failure; no blind retry or automatic rollback.
The caller serializes execution and owns external recovery.

Add an opt-in EXO_UPHY_BDK_EXPERIMENTAL provider using existing BDK
CAR/PADCTL accessors and timer. Restrict addresses to typed registers
and six B01 lanes from the pinned R91/R92/R93 Switchroot references.
Check fresh CAR/PMC state, board profile, full reference lane mux and
six independent caller-supplied proofs before access. The conservative
admission policy requires flags 63 (private clocks enabled, private
resets asserted, shared resets clear). This is not a verified physical
startup sequence. No code here changes power, reset or mux to reach it.
The board owner and proof acquisition are not implemented. Production
Nyx does not include the provider or call the new transaction. The
experimental object was compiled, not linked into a bootable image.
Provider latency means polling iteration budgets are not wall-clock
bounds. MMIO ordering and USB recovery still require real qualification.

Host: full 62-write success, 62 injected write failures, two preflight
blocks and replay PASS. R91-R93 regression PASS. Admission matrix
131072 combinations PASS. ARMv4T compile with -Werror PASS; code
2256 + 620 bytes, static data/BSS zero. Existing CI recipe extended;
remote CI not verified.

Fresh physical MEAPI sample: Hoag, revision 48, route 4, flags 185
(0xB9), supply request denied status 3, link not observed. Current
state fails the admission policy. No device write, reboot, activation,
firmware rebuild or USB configuration change. Next qualify supplies,
shared reset/clock/isolation ownership and independent recovery before
attempting physical UPHY or PCIe link training.
