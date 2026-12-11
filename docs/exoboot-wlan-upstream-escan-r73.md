# R73 - reuse upstream FullMAC scan handling

Parent b84e5090. Adapt the multi-BSS iteration pattern in
Windows-for-Switch-Drivers bcm.c SwWifiEvent (GPL-2.0,
a9b8428ed5c01a022bb615a3201ac99e8c9b8f42), retaining the stricter
existing Exoboot v109 and D11AC parsers rather than importing
Windows kernel dependencies. The existing normalized ESCAN
accumulator accepts 1..32 BSS records per event, with exact length
and count, checked offsets, bounded records, deduplication and
atomic cache publication. Any malformed record invalidates the
pending scan; the preceding completed cache remains unchanged.
Open ESS without privacy, RSN or vendor IE may be classified as
advertised open; other ambiguous cases remain unknown. This is
conservative: some genuine open networks still appear unknown.

Integrate the accumulator into R71 backend scan lifecycle.
Reject selection and alternate publication while scan is active;
consumed sequence cannot be reused after abort. Expire incomplete
scan on backend polling, retain completed cache only under its
existing TTL. Backend epoch changes invalidate pending scans.
No firmware commands or hardware provider. The input is still
normalized ESCAN, not an unvalidated raw event envelope.
The Linux v6.12 fweh.h reference was obtained; additional
reference retrieval received HTTP 429 and was not assumed.

Native x86-64, AArch64/QEMU and ASan/UBSan each PASS:
4364 ESCAN cases, 584 completed scan list, 65569 RSN cases,
65536 D11AC classifications plus v109 bounds and open
classification, 12 backend lifecycle scenarios (56 synthetic
outgoing frames). Extend CI sanitizer coverage.
Nyx ARMv4T build PASS, 585285 bytes, SHA-256
b19c5465d810e824866c1508526e436f6d260b377f6e40022d7a072295c49c8e.
Identical to R68n63: no new production caller; linker removes
inactive code. Existing RWX warning. No device contact,
installation or real association. WPA2 supplicant and physical
PCIe/FullMAC remain unqualified; no claim of complete driver port.
