# Obsidian R22 — density, identity and operation views

- Preserve the vertical UEFI shell and native callbacks.
- Reuse the early boot double-chevron mark. Use existing font symbols for
  12 navigation routes, without shipping image assets or a new font.
- Overview: six data tiles (3x2), four direct routes, no fabricated readings.
- Backup/restore: separate named operation status and scrollable log.
- Package1/2: two independently scrollable panels for MAIN and SAFE.
  No change to storage access, dump or restore implementation.
- EXR: isolate the receive transaction state from LVGL and guest execution.
  A timeout keeps the pending request; a short read or error is terminal.
  This is a prerequisite for bounded polling, not a resident service.
  Existing session wrapper still blocks and needs explicit UI entry.
  No change to HOS/L4T handoff or hardware controller ownership.

Acceptance: devkitARM complete build, 20 route checks, 7 geometry checks,
and EXR RX lifecycle test pass. Nyx: 496557 bytes, +1704 from R21.
SHA256 38f8c0c24f22e267b9073cb7093c34c41967396dab8ac87b5804a727a27fc471.
Payload unchanged. Host geometry is source-level; physical screen/font
rendering, scrolling, real backup/restore and USB not tested. SD absent.
Other nested native dialogs remain to migrate. Do not consider R22 a
completed interface or a resident BMC.
