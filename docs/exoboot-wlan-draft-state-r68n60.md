# R68n60 - WLAN editor draft states

Parent 8290fe5c. Add canonical encoded-record comparison
for inactive, invalid, removal confirmation, clean and dirty
draft states. Ignore unused profile slots and padding. Reject
invalid selections before displaying a profile. Reset validates
the original snapshot and restores it even if the current count
is invalid. Distinguish primary, backup and absent snapshots
and invalid records from SD read errors in the GUI. Display
the actual storage qualification blocker beside the disabled
Save button. No save action or credentials/network activation.

143 draft cases each native x86-64, AArch64/QEMU and ASan/UBSan.
SD mount/WLAN integration 22, FatFs 47, visual 27, routes 34,
MEAPI 240 (234 passed, six skipped). Visual tests are source
checks, not physical screen rendering.
Nyx ARMv4T build 574557 bytes SHA-256
25d95bfe546af4efdca65add0954a71ceacd604a0844301c74b3bcf127d82904.
Existing unused helper and RWX warnings remain.
No target contact, physical SD test or installation.
Next: prepare review of pending public profile changes and
explicit local save admission; no live writes before qualification.
