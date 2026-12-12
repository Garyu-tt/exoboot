# R105 - B01 UPHY preparation dependency checks

Physical Hoag remains on confirmed A (R103), sequence 6, both hashes
match. FPS and CAR/PMC evidence unchanged: SD3 FPS0 / POK, LDO1 direct
mode disabled / POK absent, management clock gate off, flags 185.

Add a pure C dependency evaluator and a matching host diagnostic for
B01 board-reference register prerequisites. SD3 mode bits are only
considered in direct control mode. LDO1 direct mode, selector and POK
are checked independently, followed by management clock, shared reset
and private controller prerequisites. Output mask is descriptive only.
Live expected mask 252 (six observations); zero is not permission to
write or evidence of physical voltage, clock frequency or isolation.
C model verified against live and reference samples, 16384 combinations
and invalid evidence. No actual regulator or clock changes, no firmware
deployment, no electrical qualification or independent recovery proof.
Existing USB remains available. Host and C checks do not establish
cross-sample atomicity. CI workflow expanded; hosted CI not checked.
