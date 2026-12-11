# R68n61 - WLAN draft review

Parent d9670011. Add a canonical validated draft comparison by
stable profile ID, with added, removed and modified counts.
Report priority, automatic policy, network metadata, credential
reference change (without its value), and relative ordering.
Index shifts from pure insertion/removal are not reorder events.
Maximum 32 entries. Invalid input leaves output unchanged.
New scrollable Review Changes detail page displays escaped SSID
and public metadata. No SD operations or association in review.
Save remains disabled. The editor itself does not yet add profiles.

4358 cases per native x86-64, AArch64/QEMU and ASan/UBSan.
Coverage includes removal masks, priority changes, full replacement,
relative reordering, combined flags and invalid input. CI extended.
SD/WLAN 22, FatFs 47, visual 27, routes 34, MEAPI 240
(234 passed, six skipped). Visual checks are source-level only.

Nyx ARMv4T build 577709 bytes, SHA-256
0564468bffd17abfba1e6da1230e94d393fc9b0bd04e6aba85850d082b20b4a3.
Existing unused helper and RWX warnings remain.
No target contact, physical SD test or installation.
Next: local-only profile creation and validation in RAM, without
credential capture or association until their backends qualify.
