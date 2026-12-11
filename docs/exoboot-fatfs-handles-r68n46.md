# R68n46 - track open FatFs handles per volume

Parent 9558f9d5. Count successful public file and directory opens
in the writable non-reentrant FatFs configuration. Count root
directory opens too; decrement only after successful close.
Saturate instead of wrapping. Checked volume sync rejects nonzero
count before disk I/O, and checked SD retirement inherits this gate.
Existing legacy mount/unmount behavior remains unchanged; successful
mount creates a fresh counter. No change to USB or raw block paths.
This is cooperative accounting for valid serialized API use, not
identity tracking, protection from copied handles, or a DMA fence.
Legacy remount can invalidate handles, so this is not full ownership
enforcement. No automatic recovery or GUI save enablement.

35 real FatFs RAM-disk scenarios each native x86-64, AArch64/QEMU
and ASan/UBSan. Six new scenarios cover simultaneous handles, root
and subdirectory lifetimes, repeated close, failed opens, failed
file close and successful subsequent retirement. 715 reads, 231
writes, 123 syncs each. Visual 27, routes 34, MEAPI 240 (234 pass,
six skipped). Existing CI exercises the expanded suite.

Nyx ARMv4T build 568085 bytes, SHA-256
68835faf084f04899fd0a512597ea4b2e52df3568c09f9b57fa6d1184c4c8ae2.
Existing unused helper, misleading indentation and RWX warnings.
No physical SD or console contact, activation or installation.
Next: qualify legacy call sites and shared physical ownership
before connecting checked retirement and WLAN save to the UI.
