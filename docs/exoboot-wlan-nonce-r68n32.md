# R68n32 - WLAN nonce reservation lifecycle

Baseline 167f6ff3. Portable reference model for WCR1 AES-GCM
nonce issuance. Dedicated non-reused key identity, fixed 32-bit
WCR1 domain and big-endian 64-bit counter. Reserve batches of
64 counters before issuing any nonce. Backend compare-and-reserve
must durably advance an exclusive high-water mark and acknowledge
only after persistence. Lost acknowledgment burns the range;
reboot starts at persisted high water and discards unused values.
Fail closed on missing key identity, read or reserve failure,
stale reservation and counter exhaustion. No wrap or fallback.
A failed output request leaves caller output unchanged.

Trust assumptions: the backend must bind state to the actual
dedicated encryption key, provide authenticated rollback-resistant
durability and never reset a counter under the same key. Caller
must serialize access, never clone an active lease or restore
live RAM snapshots, and discard old leases on key rotation.
Ordinary SD/FAT storage, CRC or backup rotation alone does not
meet these requirements. This revision models the contract,
not a persistent implementation or a hardware monotonic counter.
WCR1 profile replay remains a separate problem. No real keys,
credential records or device state changed.

16775 enumerated cases per x86-64, AArch64/QEMU and ASan/UBSan:
16641 pairs of reboot boundaries, two reserve-failure outcomes,
129 exhaustion offsets, stale reserve, invalid identity and read
failure. Mock backend preserves high water across simulated
reboots; no real power interruption tested.
Previous Mbed TLS WLAN 1551 cases, IPMI 260 cases and MEAPI
239 tests (233 pass, six skipped) pass. CI extended.
No Nyx build, console contact, hardware operation, installation
or activation. Next: key identity and storage trust lifecycle;
evaluate a qualified backend or session-only credentials if
durable rollback protection is unavailable.
