# R115 - independent V1 decoders and local Cortex-A57 link

Base Exoboot R114 00fc388bf057f17f3868b41da95b2778e9c71a76.
Extracted the wire receiver from exact Skrillex pin
1ec6b021879e220d9e1e18f8cd00e564f807cdae without changing the working
Skrillex checkout. Existing wire CI now exercises both independent
V1 decoders against every single-byte value at every position in three
valid slots (shortest, ordinary and longest allowed filename).
110592 cases, 4527 accepted, zero disagreements. Rejected receiver
calls leave output unchanged. Host GCC strict warnings PASS.

Separately extracted exact Skrillex callable witness source pin
9aa56e0427fbdef5d385c342381c569afa168abf. Local devkitA64 GCC 16.1.0
built the freestanding AMD64-only witness and linked it with Exoboot's
native return leaf using the existing CI-only linker script.
ELF64 AArch64 ET_EXEC, 143896 bytes, two file-backed LOAD segments
(RX 0xaeb0 bytes, R 0x1c60 bytes), no unresolved symbols or relocations.
Both callable symbols present. Witness object SHA256:
22bdcf8023e00af8dc025341a36147689fb5c7d15304e40bf348858a15347e1a
Linked ELF SHA256:
8d4e09fcdd64e06c7fa21ff0e0fc797554b19a9a7542a0028c52a7fe12432d7e
Different compiler from pinned hosted Linux witness; not a reproduction
of its expected hash. Both builds kept under ignored build directories.
No combined binary distributed, no license compatibility conclusion.
No execution or mapping on physical hardware, no firmware deployment,
no retry of blocked installation. This ELF is not a boot payload.
Hosted CI not checked. The remaining target work is a qualified
platform-owned memory reservation, A57 caller and recovery path.
