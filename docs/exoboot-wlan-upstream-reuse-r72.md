# R72 - upstream WLAN reuse decision

Parent 559e0489. Source audit only, not a driver port or deployment.
Freeze the existing network reference stack and focus on reusable
driver implementations rather than more GUI or model revisions.

## Pinned references (HEAD/tag observed 2026-12-12)

- https://github.com/hayato41200/Windows-for-Switch-Drivers
  a9b8428ed5c01a022bb615a3201ac99e8c9b8f42, GPL-2.0.
  Actual cached source: drivers/SwitchWlan/src/{bcm.c,bcm.h,wlan.cpp}
  and LICENSE. Chip layer 2299 lines, Windows adapter 1521 lines.
  README reports Wi-Fi on original Erista. No Hoag qualification.
- https://github.com/DanilKhmyrov/windows-switch
  29ac2fc64ba6bd2ee9c67072ec68f05181dabb07, GPL-2.0.
  Cached LICENSE and patches/nintendoswitchpkg-zzzzzzzzzzzzzzzzzzzwifi-win11only.patch.
  Patch affects SdMmcDxe/SdMmc.c and ACPI DSDT. A reference for
  comparison only, not a verified B01 provider or supported activation.
- https://github.com/CTCaer/switch-l4t-kernel-4.9
  linux-dev at 2d0059fd3167a8df756de2aa0489d4aa70a9fc15.
  Primary platform reference for Switch-specific board behavior.
- https://github.com/torvalds/linux
  v6.12 at adc218676eef25575469234709c2d87185ca223a.
  Primary generic brcmfmac source reference.

Six actual reference files cached under ignored build/r72-reference.
tools/check_wlan_upstream.py verifies exact SHA-256 pins offline.
The files are not vendored or compiled. Firmware redistribution
rights are separate from driver source license.

## Engineering decision

The Windows chip layer is smaller than the full Linux driver, but
not standalone. It depends on NT kernel/WDF resource discovery,
mapped I/O, contiguous DMA allocation, cache/memory ordering,
physical address translation, timers, file access, and registry.
The C++ layer depends on WiFiCx, NetAdapterCx, KMDF and WDI.
Source comments explicitly delegate the WPA2 four-way handshake
to Windows; chip-layer reuse alone cannot provide WPA2 on Nyx.
A mature supplicant or a qualified firmware-offload path is a
separate required component. Do not equate encrypted credential
storage with working network authentication.

Reuse decision: retain Linux/Switchroot as primary platform and
protocol references; consider the smaller Windows chip layer for
a reviewed portable implementation only after platform qualification.
Keep guest-specific Windows code separate from preboot code.
Existing R69-R71 network interfaces are sufficient for backend
integration; no new speculative protocol layer added here.

## Blocking evidence

Last recorded Hoag evidence from R68m2: flags 185, shared UPHY
reset asserted, private resets asserted, private clocks off.
R68m3 activation was blocked. No later live verification or retry.
The existing read-only diagnosis is not proof of the present
physical state. No hardware contact, firmware activation, register
operations, SD writes or new transport command in this revision.
The new source references do not change this constraint. Native
PCIe/FullMAC, DMA retirement and real authentication remain
unqualified. No claim of working WLAN or new Nyx binary.

## Acceptance

Verify pinned source integrity and reject absent/mismatching files.
No new firmware runtime or tests of upstream driver execution.
