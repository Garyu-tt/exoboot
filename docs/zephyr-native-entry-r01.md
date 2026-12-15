# ZEPHYR native entry R01 (#265)

The existing HOME+Capture hotkey now opens a single ZEPHYR detail window
rather than navigating directly to Virtual Platform. The same chord
dismisses that window if its live close control is unobstructed. No
unrelated modal is dismissed; closing the window restores the existing
underlying route. Module links invoke the existing sidebar route handler,
not new hardware or configuration owners.

Virtual Media opens the existing Virtual Platform page. Connectivity,
MEAPI, Hardware, Diagnostics, System Settings and Power open their
existing native pages; the shortcut itself performs no hardware changes.
ASMODEUS and runtime audio/display/Bluetooth are explicitly unavailable.
The five primary routes and twelve legacy route IDs are unchanged.
No HOS runtime overlay, no guest hotplug, no new storage writes.

The approved Lucide wind icon and mint/dark concept are preserved as
design requirements, not replaced by a different icon. The exact native
icon asset and matching web/in-OS renderers are pending integration.
No claim of a compiled Nyx build or on-device verification.

The separate R02-R09 media backend remains intact; further development
must register its capabilities through ZEPHYR rather than competing for
the same hotkey.
