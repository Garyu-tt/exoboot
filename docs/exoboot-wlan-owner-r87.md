# R87 - scoped platform WLAN runtime owner

Parent c8c2546b. Add a serialized owner for the existing WPA
runtime, with a 64 KiB aligned linker-owned BSS region, explicit
UTC admission and externally qualified entropy and counter
continuity. Retain the scope ticket; reject stale calls and
reentrant polling/retirement. Pending timers keep their memory
until retirement. Faulted scopes cannot reopen. The owner
does not itself start or stop upstream state machines: the
caller must stop them and confirm retirement before wo_end.
No automatic startup, hardware qualification or radio provider.

Reuse this owner in the ARMv4T handshake laboratory. Retain
its entry points in the isolated R86 Nyx candidate and verify
them with the existing symbol audit. Candidate is still ELF
only. No production call site, device operation or deployment.
Provider callbacks and raw clock samples remain external
contracts; QEMU provides test-only Linux entropy and time.
The owner uses static BSS instead of BDK heap allocation.

Acceptance: 128 clean owner cycles plus three fault cases
each native x86-64, AArch64/QEMU, ASan/UBSan (393 cases).
80 ARMv4T WPA2/network scopes and three crypto vectors PASS.
Visual 27, routes 34, MEAPI 234 passed, six skipped.
Existing pinned upstream host check script extended; remote
CI not verified. Candidate text 549624, data 82953, BSS
2389056 bytes; relative to R86 +776 text and +65552 BSS.
Normal output/nyx.bin unchanged, 585285 bytes, SHA-256
b19c5465d810e824866c1508526e436f6d260b377f6e40022d7a072295c49c8e.
Existing RWX and unused helper warnings persist.
No physical entropy qualification, EAPOL hardware transport,
key installation, real network or boot acceptance.
