# R68n4 - Connectivity wireless cache view

Baseline R68n3 e08bc5f0. Add Wireless Networks as the fifth
Connectivity row, opening the existing split detail window.
A read-only snapshot of the local runtime cache is taken on open.
No sample, expired, empty, available and invalid cache states are
distinguished. Up to 32 entries show escaped SSID, BSSID, MHz,
display signal percentage and advertised security. Long names are
truncated visually; raw SSID remains intact in the cache. Non-ASCII
and control bytes, hash and backslash are escaped; recolor disabled.
The snapshot is explicitly labeled as such; reopen to refresh.
No association, automatic scan, active-connection claim, or fake
network data. No physical producer installed, so production view
reports driver unavailable and no completed scan.

Host, AArch64/QEMU and ASan/UBSan: all 256 byte values and 256
security values plus cache lifecycle checks PASS. Native WLAN
regression PASS; 74 UI/admin/offline test methods PASS.
Source geometry checks only, not rendered or physical validation.
ARM Nyx build 541469 bytes (+1968), SHA256
a9a6d9df4cde8b8f731365b191875bee261d5ec415646325c5524b56eb88bae8.
Existing unused-function and RWX warnings remain.
No firmware installation or console contact. R68m3 activation
remains unconfirmed; the new view requires a qualified producer
and actual device acceptance. No other staged firmware modified.
