# R68n62 - add open WLAN profiles in RAM

Parent d55ed047. Add an open-network metadata editor using
existing keyboard layout and public ASCII SSID entry, 1-32 bytes.
Validate current draft, enforce 16-profile limit and reject
duplicate open SSID. Allocate provisional EXO-RAM identifiers
without collisions against original/current snapshots. These IDs
are not durable globally unique IDs. Default priority 50 and
automatic association off. No credential reference, capture,
connection or disk write. Closing the entry page clears input.
Changes are visible in the existing review page.

581 cases each native x86-64, AArch64/QEMU and ASan/UBSan.
Cover bounds, occupied IDs, duplicate checks, malformed input,
keyboard limit and reset. CI extended. SD/WLAN 22, FatFs 47,
visual 27, routes 34, MEAPI 240 (234 passed, six skipped).
Visual checks are source/lifecycle checks, not physical rendering.
Nyx ARMv4T build 581645 bytes SHA-256
1b4a816d50e3be789988ac364acfcf6a971c90c21aed3efa8ba61e0921da9d47.
Existing unused helper and RWX warnings remain.
No physical target contact, SD writes or installation.
Save remains disabled. WPA2/WPA3 creation, persistent identity,
credential backend and native association remain unqualified.
Next: improve public SSID byte entry and selection from cached
scan results, with explicit unsupported security handling.
