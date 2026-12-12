# R68n48 - volatile SD session identity

Parent e20db627. Track cached raw CID, sector count and a
monotonic volatile 64-bit successful initialization epoch.
Invalidate before initialization/retry, SD deinit and observed
removal. Snapshot and matching APIs check current presence,
initialized state and cached identity, latch invalidation on
mismatch. A new successful initialization cannot reuse old epoch;
exhaustion refuses identity. Checked SD retirement checks the
same identity before and after volume sync/card readiness.
No new SD commands, logging of CID or persistent identity storage.

CID is cached, not a fresh read or cryptographic proof. A rapid
unobserved removal/reinsertion without reinit may go undetected.
No DMA, raw access or physical ownership proof. Legacy paths
remain unchanged except for observational bookkeeping. New
identity tracking does not grant write permission or enable WLAN
save. No console contact, hardware tests or installation.

1299 predicate/lifecycle cases each native x86-64, AArch64/QEMU
and ASan/UBSan: every CID bit, presence/init/capacity matrix,
1024 epochs, invalid initialization, exhaustion and sample
quarantine using the existing owner model. Real FatFs 39,
visual 27, routes 34, MEAPI 240 (234 pass, six skipped).
CI extended. Nyx ARMv4T build 568597 bytes, SHA-256
9b19c54df4fd96058926fbbf9c7478909a107eb16c29ff3e475d7c1cf1d2a747.
Existing unused helper, indentation and RWX warnings.
Next: bind identity snapshots to ownership lifetimes on a
serialized test backend and audit all raw SD callers.
