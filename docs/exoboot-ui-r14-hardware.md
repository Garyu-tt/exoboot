# Obsidian R14a - physical UI acceptance and legacy palette correction

Baseline R13 d68ac9b3. On the connected Switch Lite (Hoag, Mariko),
the authenticated MEAPI update path staged, verified and activated
538533 bytes, preflight slot 01, then reloaded successfully.
Physical frame captures showed neutral legacy background #2d2d2d
and header #3d3d3d, overriding the intended Obsidian surfaces.
R14a maps only legacy neutral backgrounds 0 and 0x2d2d2d, and the
existing factory pair, to Obsidian. The configuration file is not
rewritten. Other custom backgrounds retain their existing behavior.
The color preview uses the mapped palette when applicable; preview
interaction itself has not been accepted on hardware.

R14a 538861 bytes, SHA256
c34afe4486c82d01d25ef9e7e808ffe67e59c9431eba3e7a37f3c2ca2c491a2e.
Staged, verified, preflight slot 02, activated and reloaded using
MEAPI. Authenticated info returned after both reloads. All twelve
sidebar routes passed on actual hardware via pointer pulses and
route-ID readback; System Overview opened in the right pane and
sidebar navigation closed it and selected Storage. Actual compressed
EXR captures: build/r14-boot.ppm, r14-storage.ppm, r14-overview.ppm,
r14a-boot.ppm, r14a-overview.ppm, r14a-storage.ppm (local build
artifacts, not committed). Boot, Storage and Overview inspected;
new captures show the Obsidian palette and persistent sidebar.

34 route, 16 geometry/lifecycle and 6 MEAPI Python checks pass.
Existing unused-function and RWX warnings remain. No NAND writes,
partitioning, backup/restore or boot payload execution performed.
Firmware files on SD were updated via native authenticated path.
Physical controller focus, every nested page, live operation screens,
custom color preview and cold boot remain unqualified. MEAPI reports
legacy revision 48, not a unique binary identity; the confirmed
activation, reboot and changed framebuffer provide revision evidence.
