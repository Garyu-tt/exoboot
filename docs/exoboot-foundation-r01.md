# Portable foundation R01

Three host-testable seams for issues #5, #10 and #12. No changes to existing
bootloader/Nyx code, physical devices or firmware. These are intentionally
not advertised as working target features.

- Block API: bounded LBA-to-byte translation; sector geometry 512/2048/4096,
  read-only enforcement, explicit backend errors and flush. Next: implement
  actual FatFs RAW backend with checked file length, seek and sync; test
  segmented FAT32 handling and read-only ISO, then evaluate QCOW2.
- UI catalog: 21 stable action IDs across five tabs, mapping README feature
  groups and new planned services; not exhaustive parity and no LVGL bindings.
  Next: inventory actual Nyx menu callbacks, bind one read-only view, retain
  Classic Nyx as fallback, then controller/touch navigation.
- BMC interface: disabled by default, absent/unknown provider yields zero
  capabilities; heartbeat errors are diagnostic only. No hardware or firmware
  implementation; future providers must enforce bounded operations. No
  recovery/power capability until a corresponding validated interface exists.
- Acceptance: strict GCC/Clang host tests with sanitizers; firmware build and
  actual target integration remain separate.

Agent handoff: each workstream owns its own directory/adapter; do not edit
existing boot routes for experimental services without parity tests. Keep all
three issues open until their full acceptance criteria are met.
