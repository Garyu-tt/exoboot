# R137 - reusable architecture stack bridge

R136 ARM64 callable run 49015444101 completed successfully.
Extract the synchronous AAPCS64 stack bridge into an architecture
module with a typed single-context callback and checked stack geometry.
The hosted witness uses it through a small typed adapter. Validate
alignment, overflow and exclusion of the current SP. Test ordinary
arithmetic callbacks and stack restoration separately from the guest.
The caller still owns stack memory, sizing, interrupt policy and
normal return; no exception recovery, EL transition, hardware
mapping or launch is supplied. No Switch deployment.
