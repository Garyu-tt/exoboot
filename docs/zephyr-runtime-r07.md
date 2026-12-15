# ZEPHYR R07 — OS runtime only

Owner correction: no ZEPHYR overlay in Exoboot/Nyx. Firmware configures
platform services through its own existing pages. Removed the Nyx drawer,
hotkey interception and tick, preserving native menu routes and restoring
ordinary Capture. Historical native catalogs/assets remain as reference
and host-test fixtures, not linked to the Nyx renderer.

Portable shell descriptors now live in exoboot/core/zephyr_shell.h.
Runtime lifecycle accepts guest/native OS contexts only, starts with an
empty module registry, uses rightmost one-third geometry, and models
one toggle per physical chord with disconnect/stop teardown. The OS
adapter owns composition, focus, standalone key delivery, registration
and permitted service operations. This is a C contract, not a resident
service, compositor, OS driver or installed overlay.
No bootloader persistence assumed. Horizon excluded.
No hardware deployment.
