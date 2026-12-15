# ZEPHYR R06 — right-edge overlay drawer

> **SUPERSEDED by ZEPHYR R07:** This Nyx preview is historical and is not
> linked in current firmware. ZEPHYR is runtime-only; see
> [ZEPHYR runtime R07](zephyr-runtime-r07.md).

The R06 owner correction superseded the R05 split-workspace layout. The entire
ZEPHYR window occupied the rightmost floor(display width / 3) pixels at full
display height. For 1280x720 this was x=854, width=426, height=720. The
underlying screen was not resized or replaced. Inside the drawer, the same
list area showed modules, then the selected module's five sections, then its
leaves. Back returned one level. HOME+Capture closed the drawer through the
existing input handling. The approved wind icon was retained.

This historical change implemented a Nyx preview, not an overlay over a running
OS. Existing native leaf shortcuts could explicitly open legacy full-size tools
or leave the drawer; they were not resident overlay controls. The intended
runtime adapters instead had to render module content inside the drawer,
preserve the OS framebuffer/compositor, manage overlay input focus and consume
the activation chord without leaking it to the guest. The existing bootloader
could not draw over arbitrary native OSes after handoff. Skrillex guest
display/input composition and native Linux/Android compositor integration were
separate implementation and qualification gates. Horizon was excluded. No
device flashing or hardware I/O was added. Geometry regression was extended.
