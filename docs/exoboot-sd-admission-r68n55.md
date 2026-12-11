# R68n55 - opt-in SD driver admission

Parent 201aa7d3. Distinguish Nyx FatFs glue from ordinary
block callers at the existing SDMMC read/write entry points.
While the exact SD FAT registration is guarded, ordinary SDMMC1
block requests are rejected before DMA buffer selection.
FatFs glue uses the same underlying transfer and storage-profile
write policy. Reject invalid storage, buffer and zero count.
SD initialization/retry refuses an active guarded registration.
Other devices and legacy unguarded sessions retain existing
admission policy. No changes to USB or firmware update paths.

97 cases each native x86-64, AArch64/QEMU and ASan/UBSan.
Harness extracts actual driver admission and entry functions
with synthetic transfer callbacks and a host pointer-width cast.
Mount lifecycle 13 each on those platforms, including rejection
of guarded init/retry without controller callbacks. Diskio 182,
FatFs 47 distinct scenarios, visual 27, routes 34, MEAPI 240
(234 pass, six skipped). CI extended.

Nyx ARMv4T build 571445 bytes SHA-256
292d70b869c4168e992f3a2b38010395d882b3bde2353f77140b3161643a16c5.
Existing unused helper, indentation and RWX warnings remain.
Cooperative origin classification, not a security boundary:
trusted code can call the FatFs glue; no concurrency or DMA
retirement proof. Guard remains opt-in; no production caller
automatically enables it. Direct low-level controller commands
and storage-end calls remain to be audited. WLAN save disabled.
No physical SD test, console contact or installation.
