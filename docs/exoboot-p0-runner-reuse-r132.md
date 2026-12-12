# R132 - persistent runner reuse and observed stack footprint

R131 ARM64 callable run 49013137529 completed successfully.
Reuse one runner object over 32 fixed guest executions interleaved with
64 refusal/mismatch cases in the same mapped image. Verify idle state,
restored caller SP, zeroed generated page and guard protection.
Fill the alternate stack before each call with a changing pattern;
report the maximum changed-byte extent per mode and require the
bottom 4 KiB unchanged. This is only a lower bound on written stack
extent, not a proof of maximum stack depth or a bare-metal stack bound.
The Linux libc and kernel remain involved in the hosted test.
Add 128 consecutive lifecycle reuses and terminal retirement failure
to portable host tests. No board execution or firmware changes.
