# R68n47 - opt-in protected FatFs mount lifecycle

Parent 2b0e7810. A registered writable non-reentrant volume may
opt into f_guard_volume after exclusive mount with no open handles.
Ordinary f_mount/f_unmount cannot replace a guarded registration
or alias its object to another logical drive. f_mkfs rejects the
guarded physical drive; f_fdisk has an equivalent check (not built
in Nyx FF_MULTI_PARTITION=0). find_volume refuses implicit remount
of an unavailable guarded volume. f_unmount_guarded checks exact
registration and uses f_sync_volume before unregistering. Failed
retirement preserves registration and guard. No legacy caller
opts in yet. Raw SD access, device identity changes and DMA
retirement are not enforced by this cooperative FatFs guard.
An absent status does not permanently latch the media identity;
a future real backend must detect removal/replacement independently.

39 real FatFs RAM-disk scenarios each x86-64, AArch64/QEMU and
ASan/UBSan, 718 reads, 231 writes, 168 syncs. New cases cover
rejected mount/unmount/alias/format, unavailable media, failed
sync and successful guarded retirement. Visual 27, routes 34,
MEAPI 240 (234 passed, six skipped). Existing CI includes fixture.
Nyx ARMv4T build 568381 bytes SHA-256
730274cd4792b9cee131c5b65b82d1faea05d09835a240914556bf19d150c7e4.
Prior unused helper, indentation and RWX warnings remain.
No target contact, physical SD operations or installation.
Next: physical media identity and ownership admission at local
SD call sites; do not enable WLAN save without exclusive access.
