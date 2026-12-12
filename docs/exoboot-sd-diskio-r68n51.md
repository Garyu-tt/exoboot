# R68n51 - Nyx SD diskio identity and parameter checks

Parent 6bdcbfab. In Nyx DRIVE_SD disk_status/disk_initialize
report not initialized if the current cached SD identity cannot
be obtained. Read/write check non-null buffer, nonzero count,
physical sector bounds and identity before and after the existing
driver call. CTRL_SYNC uses the existing SD readiness command
with the same identity checks. Reject unknown SD ioctl commands,
null output pointers and reserved-sector subtraction underflow.
The reserved-sector setting retains its existing geometry-only
meaning. Other drives and bootloader diskio unchanged.

This is operation-level validation, not exclusive ownership.
The existing driver can retry or reinitialize during I/O; the
post-check detects an epoch change but cannot undo a write or
prevent a retry before the check. Subsequent legacy operations
can obtain a new snapshot; there is not yet a mount-wide epoch
fence. Cached CID and sampled presence do not prove physical
identity. No changes to SD write policy, USB runtime or update
paths. WLAN save UI remains disabled.

178 cases each native x86-64, AArch64/QEMU and ASan/UBSan,
compiling actual Nyx diskio.c with synthetic driver callbacks.
CI extended. Real FatFs 43 distinct scenarios, visual 27,
routes 34, MEAPI 240 (234 passed, six skipped).
Nyx ARMv4T incremental build 569461 bytes, SHA-256
9bffd47589c7e0174ce52a819911661fdfebdee06d805c6b4222326b09ae01a6.
RWX linker warning persists. No physical SD or console contact,
installation or activation. Next: qualify mount-wide identity
and retirement; do not treat per-operation checks as a lock.
