# ZEPHYR R08 — separate-output composition reference

R07 remains runtime-only; Nyx is unchanged. A portable CPU reference
compositor copies the stable BGRX8888 OS surface into a separate host
output surface, blending a straight-alpha BGRA8888 drawer exclusively
over the right third. Hidden mode copies the latest guest frame. Source
buffers and row padding are not modified. Invalid geometry, spans or
overlap with the destination fail before writing. Provider must own
stable, disjoint backing, synchronize frames and present the output.
No scanout registration, GPU optimization, guest integration, text
renderer or real OS adapter in this revision.

Audit: Exoboot EFI GOP is preboot-only (dispatch refuses after ExitBootServices).
The inspected Skrillex default and codex/linux-system-next trees did
not expose an existing named runtime compositor. Do not repurpose GOP
as a running OS display service. Next integrate a documented runtime
display provider through a separate output surface, preserving guest
resolution and input ownership. Resolve source license compatibility
before linking across repositories.

The previous route preservation run 49667462364 passed route inventory
but failed Obsidian visual validation before ZEPHYR tests ran. Move
ZEPHYR host tests into an independent job; retain the existing visual
gate unchanged. New test covers hidden/show/hide, alpha values, stride,
guest immutability, invalid size and overlapping output. No hardware
qualification or Horizon support.
