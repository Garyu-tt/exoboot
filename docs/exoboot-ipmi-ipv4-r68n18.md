# R68n18 - local IPMI IPv4 draft

Baseline 534140b7. Add nested IP Configuration detail page and
reuse the existing public keyboard. DHCP is default; static
address, mask, gateway and DNS are editable RAM drafts. DHCP
ignores static fields. Strict dotted decimal with no leading zeros;
ordinary LAN masks /1 through /30, no /31 or /32. Validate full
static combination before future application: usable unicast host,
not subnet or broadcast address, optional same-subnet gateway
distinct from host, optional unicast DNS. Zero gateway/DNS means
unspecified. Field edits may temporarily form an inconsistent
draft; explicit Validate draft opens a local modal. No service
activation, DNS registration, DHCP request or address assignment.
No conflict probing or reachability checks. Keyboard disables
invalid characters in public field editors.

65580 enumerated cases each on x86-64, AArch64/QEMU and ASan/UBSan,
plus static combinations and invalid field atomicity. Previous
100768 IPMI tests pass; 21 visual/source and 34 route tests pass;
239 MEAPI tests (233 pass, six skipped). Guest-memory CI extended.
Nyx devkitARM build 550909 bytes (+2832).
SHA256 f9a3837bc3e8c80571940ddbe998334e30e03af648965817dba8d0ed4baf549e.
Existing unused helper and RWX linker warnings remain.
No real rendering/controller acceptance or firmware installation.

Next: versioned nonsecret config encoding, explicit save/load
using existing config_commit staging/backup policy, recoverable
failure tests. Protected password entry and real network backend
remain separate prerequisites. No console contact or activation retry.
