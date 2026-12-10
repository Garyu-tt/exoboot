# MEAPI unified transport and management boundary (R26)

Operator decision: one physical USB controller owner, MEAPI. IPMI-like
management is a service on top, not a competing gadget. Management is
passive, local input stays available, remote input is released after each
authorized action. No requirement to open a menu for normal connection.

## Migration sequence
1. Keep the proven manual EXR path and cooperative discovery pilot while
   consolidating controller ownership and teardown.
2. Move controller, endpoint, DMA and link lifecycle behind MEAPI. Expose
   logical channels (management, files, virtual storage, HID, guest USB).
   A composite or multiplexed transport needs endpoint capacity checks,
   backpressure, quotas and independent cancellation. Guests do not write
   physical controller registers while MEAPI owns them.
3. Adapt Exoboot tools, then Skrillex and cooperative OS drivers to this
   interface. Guest storage and install services must enforce guest file
   permissions, package validation and legitimate application authorization.
   USB transport alone cannot replace DBI or OS package management.
4. Evaluate BPMP residency versus a reserved A57 core using EXODUS/Tumor
   mailbox patterns. Preserve power/thermal/DRAM firmware obligations and
   validate device-memory isolation. Stock HOS/L4T ownership is not solved.
5. Network is an optional transport for the same typed management API:
   mutually authenticated encrypted sessions, explicit trusted peers,
   management VLAN/VPN, read-only discovery, role permissions, audit,
   replay protection, local revocation. No public listener by default.
   Network hardware ownership and behavior across guest hangs need tests.

## Acceptance
Concurrent local navigation and discovery; attach/detach/reconnect; no
controller double ownership or DMA surviving teardown; guest lifecycle
handoff; malformed frames; saturation isolation; authorized and denied
actions; no input seizure after loss of connection. No claim of transparent
cross-OS USB until tested on hardware.

R26 is a cooperative Nyx read-only pilot, not MEAPI residency. The pilot
requires an explicit provisioning file exoboot/usb-passive-test.bin with
a 4-byte VID/PID pair. Do not deploy this file automatically. Existing
manual USB functionality remains available. The original USB controller
shutdown API returns void and does not prove DMA quiescence; hardware
acceptance is required before activating this experimental pilot.
