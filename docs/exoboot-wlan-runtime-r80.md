# R80 - cooperative WPA system services

Parent c9a1d27d. Move the R79 laboratory timer implementation into
a reusable Exoboot runtime with an upstream 2.11 timer ABI adapter.
Bound to a single serialized owner: 64 slots, deadline/order
selection, exact context cancellation and upstream wildcard cancel,
deplete semantics, bounded dispatch (max 64), callbacks removed
before execution. Sticky fault on overflow, exhausted timer capacity,
time regression or uncertain retirement. No implicit fault reset.
The external supervisor must stop its WPA session on runtime error.

Accept either explicit monotonic 64-bit time or BDK-shaped 32-bit
microsecond counter samples, not both in a scope. Extend modulo
counter with max observed 30-second gap. Continuity must be
independently guaranteed; an unobserved whole counter wrap cannot
be detected from the raw counter. Prime the counter before use.
No register reads or hardware changes. Only relative time is
implemented by the upstream ABI adapter; wall time remains separate.

Reuse credential_entropy.h to stage bounded 1..64-byte requests
from 16-byte qualified samples. Commit output only after all
samples pass; wipe staging on exit. No physical entropy provider
is supplied, and no claim of source qualification. The laboratory
still uses Linux getrandom and newlib heap. No production allocator,
realloc adapter, EAPOL hardware transport or key installation.
Do not link the test runtime into Nyx.

363 runtime cases each x86-64, AArch64/QEMU, ASan/UBSan
(1089 runs): ordering, cancellation, deplete, overflow, callback
budget, wrap, clock continuity/mode, retirement, entropy lengths,
partial failure and duplicate samples. Existing R79 ARMv4T
handshake lab now uses the actual upstream timer ABI adapter
and wrapping counter model: 4 scenarios x 5 PASS, 3 vector
checks PASS. MEAPI 234 PASS, six skipped. CI sanitizer added.
No physical target test or Nyx build. No device installation.
