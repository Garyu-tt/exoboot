# R106 - integrate UPHY preparation admission

Combine bounded stable resource, PMIC, FPS and management-clock reads
into a single preflight sample and use its prerequisite evaluator at
entry to experimental ub_bdk_initialize. Require the existing exclusive
lease and independent proof callback in addition to register checks.
Existing per-operation CAR, mux and ownership guards remain; slow I2C
reads are outside the time-sensitive calibration loop. This is not an
atomic snapshot or continuous rail monitoring. No new PMIC/CAR writes.
Share the fixed read-only BDK provider with Nyx diagnostic callbacks.

Host capture: 33 failed reads and 33 inconsistent samples rejected;
16384 prerequisite combinations and 131072 BDK admission cases PASS.
Experimental BDK ARMv4T object compiled; normal Native Nyx built with
597965 bytes, SHA256 dafeed348d17abeb44575652b99db2535bed5bb8b92358e645684832b20c6780.
Existing linker RWX and compiler warnings remain. Experimental executor
not enabled in production image.

Physical Hoag: stage inactive B, ab-preflight, activate ACK, journal
sequence 7 with trial B and 2 attempts, reload ACK. Reconnected USB,
sequence 9 confirmed/running B, no trial, both hashes match. A retains
R103 a2bf72fe169ba73cf8e8705a23d3d87474f06dfab0f8e1f2a4225062b3c41a3e.
Post-update read-only PCIe/FPS report PASS, obstacles 252 unchanged.
Both A/B directions now physically demonstrated. No physical failure
rollback or watchdog qualification. No rail, reset or clock writes;
independent recovery and electrical qualification remain prerequisites.
Hosted CI and Safe profile not checked.
