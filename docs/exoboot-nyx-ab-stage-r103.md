# R103 - physical inactive slot staging and A/B status

On Hoag running confirmed B, read-only preflight for R95 A passed.
R103 adds authenticated read-only MA_AB_STATUS (0x20f), a fixed
96-byte response with sequence, good/trial/running slot, remaining
attempts, journal index and independent image SHA256 observations.
Re-read journal after hashing; reject inconsistent snapshots.
No new write privilege or journal format change. Host validates
response strictly. Link 200 simulated sessions, admin 13/13 PASS.
Native ARMv4T Nyx build PASS, 597965 bytes, SHA256
 a2bf72fe169ba73cf8e8705a23d3d87474f06dfab0f8e1f2a4225062b3c41a3e.

Physical MEAPI stage R103 into inactive A returned success and SHA256;
subsequent read-only preflight for that digest returned slot 0.
This qualifies real inactive-slot replacement and both-image preflight,
not activation, reboot, confirmation of A, or physical rollback.
Running B retained; R95 legacy rescue remains untouched by this path.
R103 status command itself is not live until booting R103.

Fresh Hoag supply/FPS report unchanged. Switchroot B01 Vali DTS shows
LDO1 is shared by XUSB, XUDC and PADCTL analog/PLL supply consumers.
It has direct mode, selector 1.05 V, mode 0, POK absent. This is not
an electrical measurement or proof of isolation. No PMIC or CAR writes;
USB remains the verified management path. No remote CI verification.
