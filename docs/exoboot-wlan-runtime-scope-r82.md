# R82 - unified serialized supplicant runtime scope

Parent b00cfc8c. Combine R80 timer ABI, R81 private allocator
and existing credential entropy adapter under one lifecycle
supervisor. Require an admitted provider, counter continuity
and explicit reserved arena. Nonwrapping ticket identifies
supervisor events; it is not protection against arbitrary
stale C pointers. The owner must serialize all upstream calls,
keep providers alive and stop upstream state machines before
retirement. No callback reentry from provider callbacks.
Check runtime health after each dispatched timer; failures
prevent further dispatch. Provider evidence is checked at
admission, poll and entropy requests. All-or-nothing entropy
requests limited to 64 bytes; no fallback randomness.
Retire timers before releasing arena. Pending timers leave
memory intact and fault the scope; after cancellation it may
be cleaned but not reopened. A clean scope can reopen with a
new ticket. This is not an automatic fault-recovery mechanism.

The QEMU-only provider uses Linux getrandom through the actual
existing entropy adapter, with explicit laboratory evidence.
Reuse actual upstream supplicant and authenticator, private
64 KiB arena and wrapping clock. Each of 16 exchanges in a
single executable opens and closes an independent scope,
checks stale tickets and complete arena wipe. Five runs
(80 exchanges) PASS plus three vector checks.
Native, AArch64 and ASan/UBSan each 128 clean generations and
seven fault scenarios PASS (405 cases). Includes partial
entropy failure, lost counter continuity, pending timers,
invalid free, evidence revocation, oversized request and
failure during first of two due callbacks. Extend pinned
upstream host check script with scope acceptance. MEAPI
234 passed and six skipped. No remote CI run verified.

No production Nyx caller, physical entropy provider, BDK
memory reservation, real radio, DMA or key installation.
Wall clock still laboratory-only. No target contact,
firmware change or installation. Full WPA3 target port
remains separate.
