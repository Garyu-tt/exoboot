# R68n57 - protected FAT diagnostic admission

Parent 507ed66b. Guard nine additional storage API entries:
SD extension register, SCR, SSR, function mode, DDR200 support,
performance enhancement and extension register enumeration,
MMC EXT_CSD and partition selection. Existing shared management
guard rejects SDMMC1 operations during protected FAT registration.
Other valid operations retain existing behavior. Validate required
buffers and extension read length. No new commands or write policy.
f_guard_volume now rejects an already guarded registration rather
than granting a second acquisition. No change to ordinary mounting.

Management shutdown predicate 16 cases per native x86-64,
AArch64/QEMU and ASan/UBSan. Nine new diagnostic guards checked
at source level only, not executed. Real sd.c/diskio/FatFs
integration 14 cases per platform; added repeated guard rejection
with no controller I/O. Admission 97, diskio 182, FatFs 47,
visual 27, routes 34, MEAPI 240 (234 pass, six skipped).
Nyx ARMv4T build 572061 bytes, SHA-256
0b76a6f26e9e93fc24c087f4961330866cecd22e451f5f2456417a81ae6f8a1f.
RWX linker warning remains.

Cooperative API checks, not complete physical arbitration.
Direct low-level controller APIs, concurrent callers, DMA
retirement and power-loss durability remain unqualified.
No automatic guarded mount or WLAN save enablement.
No physical SD test, target contact or installation.
Next: test explicit admission/retirement contract with
the synthetic integrated backend; avoid claiming hardware proof.
