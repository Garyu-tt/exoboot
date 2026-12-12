# R85 - Nyx station link audit

Parent ff081be4. Extend the pinned ARMv4T station object with
explicit UTC anchoring to the active monotonic timer scope.
No wall-time value invented: require an external trusted UTC
sample (2000 through signed 32-bit Unix time limit), reject
replacement within a scope, invalid microseconds and overflow.
No direct PMIC RTC read or qualification; caller must obtain
and validate the sample and guarantee counter continuity.
QEMU uses a synthetic known UTC value.

Initial Nyx link failed because the upstream diagnostic
snprintf calls pulled in newlib floating-point formatting and
its allocator, requiring undefined __end__ via _sbrk_r.
The reachable station diagnostic formats use %u and %s.
Introduce a bounded, allocation-free restricted formatter
(literal, %u, %s, %%); unsupported formats return -1.
Map only upstream os_snprintf under EXO_WPA_ARENA; no global
libc symbol overrides. Not a general printf replacement.
No change to BDK heap or arbitrary heap start definition.

tools/check_wlan_nyx_link.sh uses the existing Nyx Makefile's
object list and linker flags to produce a separate offline ELF
and map under build/wlan-nyx-audit. Force retention of station,
runtime and UTC entry points; verify no unresolved symbols,
no _sbrk_r/_malloc_r, no authenticator/lab symbols.
No new production caller. No binary conversion, activation,
hardware contact or deployment. Existing RWX linker warning.
Final station object: text 46566, data 0, BSS 3696 (50262 bytes).
Baseline Nyx ELF: text 505288, data 79997, BSS 2321296.
Audit ELF: text 548864, data 82993, BSS 2324992.
Delta initialized sections 46572 bytes, BSS 3696 bytes; excludes
future arena reservation and transport. Existing output/nyx.bin
unchanged: 585285 bytes, SHA-256
b19c5465d810e824866c1508526e436f6d260b377f6e40022d7a072295c49c8e.

12597 differential formatter cases each native x86-64,
AArch64 and ASan/UBSan (37791 checks); 135 runtime scope cases
each architecture/sanitizer configuration (405), including UTC
admission, anchor, rollover, rejection of replacement, and
missing clock. ARMv4T public vectors and 80 handshake scopes
PASS. MEAPI 234 pass, six skip. CI formatter test added;
remote CI not verified. Final audit ELF is link evidence only,
not an executable hardware acceptance test. Real BDK clock
binding, entropy, station lifecycle caller, physical transport
and key installation remain unqualified.
