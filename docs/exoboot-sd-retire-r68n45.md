# R68n45 - checked volume synchronization and SD retirement

Parent c5d15246. FatFs sync_window propagates second FAT write
failure and retains dirty window for subsequent recovery.
sync_fs propagates FSInfo write failure and preserves dirty
flag. Add f_sync_volume for the non-reentrant writable build:
verify mounted registered object, disk status, then sync_fs.
All handles must already be closed by a serialized owner.

Add opt-in sd_unmount_checked: require initialized mounted
SD, inserted card, successful volume sync and SD status barrier,
then successful FatFs unregister before clearing mounted flag.
No new caller; legacy sd_unmount/sd_end unchanged. This is
not an exclusive lock, DMA fence or proof of durable flash writes.
FatFs configuration does not track all open handles; callers
must establish that independently. Failed retirement is not
permission to hand off the device.

Real FatFs RAM disk fixture uses f_sync_volume for final flush.
Four added cases: reject foreign/unmounted objects, inject mirror
and FSInfo failures using disposable tail sectors and synthetic
volume fields, verify preserved dirty flags and successful retry.
29 scenarios each native x86-64, AArch64/QEMU and ASan/UBSan
(706 reads, 226 writes, 120 syncs). Mock WLAN 78, visual 27,
routes 34, MEAPI 240 (234 pass, six skipped).
Nyx ARMv4T build 568069 bytes, SHA-256
1ab4990a455bf4ccc0e3f0412622178132209c2957952d2e47c9d7aca320e891.
Existing unused helper, indentation and RWX linker warnings.
No physical SD tests, console contact or installation.
Next: qualify ownership enforcement at actual SD call sites;
WLAN save UI remains disabled.
