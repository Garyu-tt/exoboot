# Obsidian R10 - grouped firmware navigation

Baseline merge 45a28a9b (R3f + R09). Twelve persistent pages now
appear in three sidebar groups: System (Overview, Boot, Hardware,
Storage), Platform (Virtual Platform, Connectivity, Remote Management),
Administration (System Setup, Maintenance, Diagnostics, Security, Power).

Existing numeric page IDs 0 through 7 are retained for MEAPI route
reporting; four new IDs are appended. Boot remains the initial page.
Group headings are noninteractive. The sidebar fits in the existing
240x592 viewport with 38px rows, 42px pitch and 24px group headings.
Overview links to the existing read-only platform snapshot, Boot,
and credits; original acknowledgements remain in a scrollable detail.
AutoRCM moves to the persistent Security page, keeping its original
callback, patched-device policy and retained button pointer for restore.
Native maintenance, diagnostic exports, power and USB control actions
are reclassified without changing their backend behavior. WLAN and
guest execution are still unavailable. No new hardware sampling at
startup. Legacy operation progress windows still isolate active work.

Validation: 33 route checks, 13 visual/geometry/lifecycle checks
(including 24 deletion permutations), 6 MEAPI Python checks.
ARM Nyx 537813 bytes (+1112 vs merge); SHA256
bc847d21daaa857a39d5818e227d484dd2e09ce420c055ba9c1a7425ba285359.
Existing unused-function and RWX warnings remain. No firmware update
or storage writes were performed. Actual font rendering, Joy-Con focus
and live route behavior require device acceptance.
