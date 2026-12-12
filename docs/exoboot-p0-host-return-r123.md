# R123 - fixed mapped native return on ARM64 Linux

Extend the R122 OS mapping test with an explicit ARM64 Linux-only
execution mode for the known 12-byte position-independent arithmetic
leaf from the linked diagnostic ELF. Check exact bytes before calling;
no arbitrary entry execution. The child has a two-second alarm and
compares 256 return values with the reference. Host instruction cache
synchronization is performed before RX protection. No Skrillex guest
execution, board launcher, or physical memory mapping.

Local Windows strict GCC build and 13 page-protection checks PASS.
All 96 single-bit changes to the allowed leaf rejected. The local host
is x86-64, so execution mode cannot run there. ARM64 callable workflow
now also triggers on the integration branch and invokes the explicit
native-return test; report distinguishes the fixed leaf from guest
execution. Hosted result pending verification. No firmware changes
or deployment; previous blocked installation not retried.
