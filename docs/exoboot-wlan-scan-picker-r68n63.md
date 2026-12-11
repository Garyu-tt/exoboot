# R68n63 - select cached WLAN networks into RAM draft

Parent 66615cbe. Add cached-network picker to the open profile
entry page. Display escaped SSID, BSSID, frequency and advertised
security. Only non-hidden advertised open networks can be added.
Recheck epoch, sequence, timestamp, count and selected identity
against the current unexpired cache before accepting a selection.
Keep exact SSID bytes, including non-ASCII and embedded NUL, with
length and zero padding. Manual keyboard remains printable ASCII.
Reuse provisional identifier allocation and duplicate detection.
No scan, association, credentials, or disk writes. Cache producer
remains unimplemented; physical network discovery is not qualified.

42248 cases per native x86-64, AArch64/QEMU and ASan/UBSan.
All 256 byte values across 33 lengths and five security classes,
plus stale snapshot and invalid selection cases. Manual add 581,
SD/WLAN 22, FatFs 47, visual 27, routes 34, MEAPI 240
(234 passed, six skipped). CI extended. Visual tests are source
and lifecycle checks, not physical display inspection.

Nyx ARMv4T build 585285 bytes SHA-256
b19c5465d810e824866c1508526e436f6d260b377f6e40022d7a072295c49c8e.
Existing unused helper and RWX warnings remain.
No physical target contact or installation. Save remains disabled.
Next: prepare protected-network enrollment state machine without
accepting or retaining real secrets before credential backend
and input isolation qualification.
