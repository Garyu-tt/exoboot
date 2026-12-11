# R68n37 - WLAN public metadata transaction

Baseline 0a55cea4. Reuse BDK config_commit helpers for WPF1.
Explicit committed reader chooses backup only when primary is
missing; never reads staging. Save compares canonical content
and source with the original draft baseline before any mutation.
Reject malformed files and conflicts. No-op save avoids writes.
Recover interrupted rename, write/sync/close staging, reread
and compare canonical content, then rotate backup and publish.
Existing viewer still uses primary-only wp_read; GUI save and
recovery indication are not wired yet.

This protects ordinary serialized editing and modeled file
operation failures, not malicious rollback, ABA replacement,
media corruption or atomic physical FAT writes. Caller must
ensure exclusive filesystem ownership, including no simultaneous
USB mass-storage host writes. No credential data, nonce state,
key material or live network changes in this format.

62 transaction cases each x86-64, AArch64/QEMU and ASan/UBSan.
Fault injection at each operation for ordinary save (15 calls),
first save and recovered save; rollback failure, short write,
corrupt stage, conflicts, invalid primary/backup, no-op and
empty list. Existing draft/read 15418 cases, visual 26, route 34,
MEAPI 240 tests (234 pass, six skipped) pass. CI extended.
No real SD or power-loss test, no Nyx build, console contact,
installation or activation. Next: explicit draft editor UI
and exclusive filesystem ownership qualification.
