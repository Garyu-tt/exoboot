# R68n38a - reconcile concurrent WLAN editor changes

Parent 39dc1dd5 contained two parallel draft editors, duplicate
Connectivity row 7 and references to two files absent from the
commit. Keep the committed wlan_draft implementation, including
two-step removal confirmation and pointer-based button dispatch.
Remove duplicate GUI, lifecycle test and CI references; restore
single menu row and explicit scroll height. Indicate recovered
backup source in the editor heading. No save binding or credential
changes. No rewrite of published history.

Revalidated 137 draft cases each native x86-64, AArch64/QEMU
and ASan/UBSan, 27 visual/source and 34 route tests, 240 MEAPI
tests (234 pass, six skipped). Nyx build 567781 bytes, SHA-256
9c7a7bee32517fa491c8d83a7a895182da3a348433a91ded1f820c7c4820ba08.
Existing unused helper and RWX segment warnings remain.
No physical console contact, installation or activation.
Next: exclusive SD ownership and explicit save lifecycle.
