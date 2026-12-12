# R104 - physical A/B update acceptance

On connected Hoag, R103 SHA256 a2bf72fe169ba73cf8e8705a23d3d87474f06dfab0f8e1f2a4225062b3c41a3e
passed preflight in inactive A. Existing authenticated activate and
reload commands ACKed. USB re-enumerated and R103 MA_AB_STATUS returned
sequence 6, record 1, confirmed A, running A, no trial, zero remaining
attempts. Both independently read image hashes match journal. B retained
R99 SHA256 ffa10312ded79272e39ac8a2dbfe8b875d02dc0f7a5dff3953a3a7d3a1048185.
This is actual B-to-A update and confirmation without SD removal.
Read-only preflight of retained B passed. No forced boot failure or
physical automatic rollback test was performed.

Host ab-preflight brackets the read-only update check with A/B status,
requires confirmed running slot and its integrity, verifies candidate
digest and exact inactive target, and refuses changed observations.
It does not arm a trial or promise atomicity across requests.
Admin 14/14 PASS, actual A-to-B read-only preflight PASS.
Existing legacy preflight retained for older images.
Physical PCIe/FPS diagnostics after reload unchanged; flags 185,
SD3 FPS0 with POK, LDO1 direct mode with POK absent, clock gate off.
No PMIC/CAR writes, no further activation, no firmware rebuild.
Hosted CI not checked.
