# R125 - use planned generated-code region and guarded stack

Accepted R124 run 49010945726, job 150749789031: all steps passed,
including mapped V2 fixed guest translation and refusal/mismatch cases.
R125 uses the prepared image's generated-code region directly in the
Linux process, with RW to RX transition, instruction cache synchronization,
one synchronous invocation and return to RW/NX with zeroing. No separate
native_code allocation. The mapped V2 witness runs on the planned stack
via a Linux-only AAPCS64 bridge; callback checks observed stack pointer
and caller checks restoration. Use 64 KiB stack for hosted library calls,
not a qualified bare-metal stack bound. Existing child alarm and fixed
source-pinned guest remain. No arbitrary guest input or firmware entry.
Local strict host compile and Cortex-A57 assembly compile PASS.
Actual new execution requires ARM64 CI; no physical Switch launch,
MMU register changes or firmware deployment. No retry of blocked install.
