# ZEPHYR native entry R01 (#265)

> **SUPERSEDED by ZEPHYR R07:** This Nyx entry prototype is historical and is
> not linked in current firmware. ZEPHYR is runtime-only; see
> [ZEPHYR runtime R07](zephyr-runtime-r07.md).

The R01 prototype made the existing HOME+Capture hotkey open a single ZEPHYR
detail window rather than navigate directly to Virtual Platform. The same
chord dismissed that window if its live close control was unobstructed. No
unrelated modal was dismissed; closing the window restored the existing
underlying route. Module links invoked the existing sidebar route handler,
not new hardware or configuration owners.

Virtual Media opened the existing Virtual Platform page. Connectivity,
MEAPI, Hardware, Diagnostics, System Settings and Power opened their
existing native pages; the shortcut itself performed no hardware changes.
ASMODEUS and runtime audio/display/Bluetooth were explicitly unavailable.
The five primary routes and twelve legacy route IDs are unchanged.
No HOS runtime overlay, no guest hotplug, no new storage writes.

The approved Lucide wind icon and mint/dark concept are preserved as
design requirements, not replaced by a different icon. The exact native
icon asset and matching web/in-OS renderers are pending integration.
No claim of a compiled Nyx build or on-device verification.

The separate R02-R09 media backend remains intact; further development
must register its capabilities through ZEPHYR rather than competing for
the same hotkey.

## R02 native icon

The approved Lucide wind v0.456.0 SVG is retained with upstream license
and a 24x24 packed 4-bit alpha raster, generated from its three circular
arcs and horizontal segments with round stroke caps and 5x5 sampling.
Nyx reuses its existing decorative icon renderer, mint #8DE1D3, without
allocating a navigation route or adding an input target. The original SVG
is available for later web reuse. No build or hardware verification yet.
