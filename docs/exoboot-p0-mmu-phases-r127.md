# R127 - separate staging, ready and execution MMU snapshots

Accepted R126 ARM64 callable run 49011576447, success.
Previously the offline MMU model only described all-RW/NX staging and
the final state where both static and generated code were RX. Add the
missing ready state: static code RX, constants R, generated region RW/NX,
workspace and stack RW/NX. Preserve previous numeric API values 0/1.
The independent auditor checks all three phases. With the current 4 KiB
fixed witness, exactly one generated-page descriptor differs between
ready and executing; only AP read-only and PXN change. This is an offline
comparison, not an in-place descriptor update or a live transition.

Local strict GCC PASS: 589824 single-bit mutations rejected across three
phases and two fixtures; 1536 page-walk observations; two one-descriptor
comparisons; existing ELF and preparation regressions PASS.
No live register writes, TLB/cache maintenance, physical allocation,
firmware deployment or hardware execution. No retry of blocked install.
R127 hosted CI not yet verified.
