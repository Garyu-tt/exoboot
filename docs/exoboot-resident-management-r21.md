# Exoboot resident management architecture R21

Requirement: plug cable and connect from a paired management client without
entering Nyx, selecting a menu, or depending on the guest OS. An application
hang must not stop management. Power-cycle/reboot may interrupt USB electrically;
the host must reconnect, identify a new boot generation and never replay a
mutating request. Full power removal is outside a SoC-resident service's reach.

## Evidence and boundaries
* bootloader/main.c ipl_main initializes HW, heap and SD before auto-launch.
* bootloader/hos/hos.c holds USBD, USB2 and DMA in reset for sleep validation,
  launches secmon and parks BPMP. Do not remove those guards.
* bootloader/l4t/l4t.c transfers BPMP execution to L4T firmware. BPMP is not a
  free, dedicated BMC during Linux or HOS operation.
* Nyx and current EXR session are synchronous and share the physical USB-C
  controller with the guest. A menu-independent resident requires ownership
  arbitration, nonblocking transport, memory isolation and lifecycle support.

## Delivery gates
1. R21: WinUSB discovery descriptors, strict control requests, host/firmware
   build acceptance. This eliminates manual driver binding on compatible new
   device enumerations; it does not enable resident mode.
2. Preboot: split transport into bounded init/poll/stop operations, initialize
   in early IPL after hardware setup and before GUI/autoboot, keep service
   alive independent of menu, use explicit arbitration with UMS/HID and
   nonblocking maintenance. Prove cable attach/detach during boot without
   delaying boot or leaving DMA active.
3. Controlled guests: reserve a physical USB controller and memory region for
   management, implement an explicit handoff contract with Skrillex or a
   cooperative Linux guest. Protect both memory and device ownership. Preserve
   the required BPMP power/thermal/DRAM functions. No unverified secure monitor
   patch or replacement of vendor firmware.
4. Independent hardware path: for stock HOS, arbitrary OS hangs and cold
   power/reset, a separately powered management MCU with a dedicated
   communication path is the reliable solution. If a single external cable is
   mandatory, audit board-level USB topology, data role, hub/mux and power
   before designing it. Do not assume an installed modchip has spare resources,
   a host-facing USB interface, or reset control.
5. Pair a trusted host once, authenticate commands, lock out unauthenticated
   writes/power controls; retain local recovery. CRC32 is not authentication.
   Do not auto-enable R20's unauthenticated command session.

## Acceptance matrix
No menu interaction after provisioning; attach before boot, during UI, during
guest boot, at guest idle, during a guest hang, and after guest reboot.
Measure reconnect and heartbeat, test watchdog and graceful power transitions.
Verify SD integrity, temperatures and normal USB ownership. Distinguish
Hekate/Nyx hang from A57 guest hang and BPMP/USB controller failure. Report
unsupported stages rather than treating host enumeration as a complete pass.

R21 only changes USB discovery, not resident execution or power state.

## R21 validation
- Host MS OS descriptor layout/length/GUID and strict EP0 tests pass.
- Obsidian visual regression 7/7, full devkitARM build passes.
- Nyx 494853 bytes, 648 bytes over R20.
- SHA256 9985130ff5857c5e7abea060c2c610c581014bee1d989222a412c3777ff35d85.
- Payload SHA256 unchanged e6a1831d72e8af21aed44e4ec59c0c615214c90251a591c8e7e538c0b4c95ac5.
- Windows descriptor discovery: bcdDevice 0x0101; actual automatic binding,
  enumeration, and host transfers are not yet verified on physical hardware.
