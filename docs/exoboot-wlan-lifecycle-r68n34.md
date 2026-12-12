# R68n34 - end-to-end WLAN credential reference tests

Baseline 534e73e0. Compose actual credential_entry, wlan_key_scope,
wlan_nonce, WCR1 record and pinned Mbed TLS AES-256-GCM.
The test submits a synthetic passphrase through the editor callback,
checks editor wipe, creates an authenticated encrypted record and
recovers the original data via a trusted synchronous consumer.
Test simulated reboot at each of 129 lease boundaries, three
reservation/encryption failure cases, all 1312 single-bit record
mutations, key change, old-scope revocation and provider failure.
A new key may start a new counter; an old record is rejected by
the new key. No production rotation or migration implementation.

1448 lifecycle scenarios plus 1551 existing record cases on each
native x86-64, AArch64/QEMU and x86 ASan/UBSan with actual Mbed TLS.
Existing IPMI Mbed TLS 260 cases and MEAPI 239 tests (233 pass,
six skipped) pass. Existing pinned-source CI runner now executes
both WLAN suites. No new production call sites.

Key, current binding and durable counter are simulated in memory.
No proof of persistent rollback resistance, physical key isolation,
hardware entropy or real input/capture qualification. The test
uses fixed public synthetic keys, never real credentials. Actual
record replay under the same key remains unresolved. No Nyx
rebuild, console contact, hardware operation or activation.
Next: assess storage backend requirements and design non-secret
profile selection and explicit unavailable states for Nyx.
