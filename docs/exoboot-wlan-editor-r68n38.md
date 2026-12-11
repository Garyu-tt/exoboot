# R68n38 - Nyx WLAN public profile draft editor

Baseline 642a3cab. Connectivity / Edit Wireless Profiles opens
a committed public metadata snapshot, including backup only if
primary is absent. Invalid or unreadable storage disables editing.
Dedicated RAM draft with original snapshot, previous/next,
priority +/-1 bounded at 0..100, requested auto-connect toggle,
two-step metadata-only removal and reset. Any other edit cancels
removal confirmation. Close/refresh clears state and widget
references through the tracked detail cleanup. No live connection
or credential mutation. Save to SD visibly disabled until
exclusive filesystem ownership and save lifecycle are qualified.

137 draft scenarios each x86-64, AArch64/QEMU and ASan/UBSan;
27 visual/source and 34 route tests (including extracted actual
detail cleanup); MEAPI 240 tests (234 pass, six skipped).
Nyx devkitARM build 572261 bytes, SHA-256
a6575af8dc0d7fc3832e951b393d4a185ca029bae7e6992971adc630e6fd9468.
Existing unused helper and RWX segment warnings. Physical rendering,
input origin and SD ownership have not been qualified. No actual
secrets, console contact, installation or activation.
Next: exclusive filesystem ownership and explicit commit UI;
separate trusted credential storage and WLAN driver remain open.
