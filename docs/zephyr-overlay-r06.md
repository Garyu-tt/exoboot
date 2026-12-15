# ZEPHYR R06 — right-edge overlay drawer

Owner correction supersedes R05 split-workspace layout. The entire ZEPHYR
window occupies the rightmost floor(display width / 3) pixels, full display
height. For 1280x720 this is x=854, width=426, height=720. The underlying
screen is not resized or replaced. Inside the drawer the same list area
shows modules, then the selected module's five sections, then its leaves.
Back returns one level. HOME+Capture closes the drawer via existing input
handling. Approved wind icon is retained.

This change implements a Nyx preview, not an overlay over a running OS.
Existing native leaf shortcuts can explicitly open legacy full-size tools
or leave the drawer; these are not resident overlay controls. Runtime
adapters must instead render module content inside the drawer, preserve
the OS framebuffer/compositor, manage overlay input focus and consume the
activation chord without leaking it to the guest. The existing bootloader
cannot draw over arbitrary native OSes after handoff. Skrillex guest
display/input composition and native Linux/Android compositor integration
are separate implementation and qualification gates. Horizon is excluded.
No device flashing or hardware I/O added. Geometry regression extended.
