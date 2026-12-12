# R68n36 - WLAN public metadata draft and read qualification

Baseline b3b526cc. WPF1 encoder stages and validates canonical
public records before publishing output. Draft lookup, policy
edit and removal by stable UUID, not display SSID or row index.
Priority 0..100; automatic flag 0/1 is a request only. Removal
does not delete credential records, revoke keys or change live
network state. Draft methods assume a decoded, valid list;
the encoder revalidates it. No persistent write or GUI edit
binding in this revision.

Mock FAT tests use actual wp_read and enforce read-only opening,
single close after successful open, unchanged caller state on
truncated/oversized/invalid files and open/read/close errors.
Reject null destination before opening. No physical SD tested.

15418 cases each native x86-64, AArch64/QEMU and ASan/UBSan:
17 list sizes, insufficient output capacities, truncated input,
oversized file, I/O faults, missing paths, policy combinations,
removal and duplicate identity rejection. Existing parser 1626
cases, 26 visual/source tests, 34 route tests, 240 MEAPI tests
(234 passed, six skipped) pass. CI extended.

No cryptographic provider or actual credentials used. No Nyx
rebuild, console contact, installation or activation. Next:
staged public metadata save with stale-draft detection, then
explicit local editor UI. Trusted secret storage remains separate.
