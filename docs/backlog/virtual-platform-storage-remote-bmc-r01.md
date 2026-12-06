# Exoboot — virtual platform, storage, remote management and optional BMC backlog (R01)

Owner decisions, 2026-12-06. This is a task backlog, not a claim of implemented functionality.

## P0 — architectural invariants (all releases)

- [ ] Preserve all existing Hekate/Nyx functionality and native boot paths, including existing emuMMC modes and USB functionality, without regressions.
- [ ] PicoFly and all other modchips are OPTIONAL. Software-only Exoboot is the default. Existing supported chipless boot paths on early unpatched Switch revisions must remain functional.
- [ ] No hard dependency on BMC presence, firmware, communication or hardware modifications. Missing/unrecognized BMC must never block boot, virtual storage, Skrillex or software remote management.
- [ ] New functionality is additive; profile-selectable, with native fallback. Test no-modchip, supported modchip and unavailable BMC configurations.
- [ ] Advertise only capabilities actually verified on hardware; no mandatory firmware flashing or hardware modifications.

## EXO-VIRT — standardized virtual PC platform (P0/P1)

- [ ] Define versioned virtual hardware contract and profile-specific execution modes; Skrillex opt-in per instance, off by default. Coordinate with Garyu-tt/skrillex.
- [ ] Generic x86-64 PC profile: CPUID/CPU, MMU, memory ordering, timers, APIC/IOAPIC, ACPI, UEFI, PCI, AHCI/NVMe, baseline VGA/GOP, USB HID/xHCI, E1000-class network and HDA audio. Evaluate feasibility rather than requiring exact device models prematurely.
- [ ] Native ARM/Horizon profiles and separate Tegra backend; optional VirtIO/accelerated device models.
- [ ] Acceptance: boot original Arch Linux x86-64 ISO, install to virtual disk, reboot, validate basic devices.
- [ ] Acceptance: boot original Windows 10 x64 ISO, install and reboot using inbox drivers for supported baseline devices; GPU acceleration is separate. Linux success alone does not prove Windows compatibility.
- [ ] Validate CPU exceptions, privileged execution, interrupts, DMA/device isolation and recovery.
- [ ] Later: FreeBSD, ReactOS and Windows 11 (vTPM/Secure Boot as appropriate).

## EXO-STORAGE — file-backed virtual disks (P0/P1)

- [ ] Unified block abstraction: local file, existing emuMMC, optional remote backend.
- [ ] RAW/IMG baseline; evaluate QCOW2 as preferred advanced format and VHDX alternative. VHD/VMDK import/export as feasible. No proprietary image format.
- [ ] Create, attach, clone, resize virtual disks; snapshots where supported; attach original ISO as read-only virtual optical media.
- [ ] Handle FAT32 single-file size limit through compatible segmentation or alternative filesystem; document filesystem and boot-stage constraints.
- [ ] Keep both original file-based and partition-based Hekate emuMMC modes fully operational. Mark Legacy / Compatibility Mode in new workflow, but never remove or force migration.
- [ ] Optional non-destructive emuMMC import/conversion with original preserved; verify image integrity, boot partitions/metadata and eMMC semantics. New image formats for native Horizon require compatible runtime and validation.
- [ ] Profile-driven eMMC/AHCI/NVMe/VirtIO devices; crash consistency, flush/barriers, backup/restore and read-only tests.
- [ ] Organize ISO, disk, machine profile and snapshot files separately; no dependence on PicoFly.

## EXO-REMOTE — low-level USB KVM and virtual media (P1)

- [ ] Review Hekate BDK USB/display code and existing Switch streaming projects (SysDVR and Switch Frame Tap) for compatible, licensed reuse. Horizon-specific capture APIs are not assumed available in bootloader.
- [ ] R01: USB framebuffer capture in Hekate/Nyx; measure bandwidth, FPS and latency.
- [ ] R02: authenticated remote keyboard, mouse, gamepad and touch events mapped to supported local UI.
- [ ] R03: versioned USB transport for video, input, logs, control, optional audio/file/media channels; host client and reconnect behavior. Preserve existing UMS/HID modes.
- [ ] R04: investigate hardware video encoding and audio; simple framebuffer fallback.
- [ ] R05: optional resident Tegra runtime after guest handoff, with explicit USB/display ownership, isolation and guest virtual input. Native Horizon compatibility separately validated; bootloader-only remote management is a valid standalone milestone.
- [ ] Remote read-only ISO mount and optional remote virtual disks; safe unmount and local fallback.
- [ ] Remote boot selection, reboot/recovery and telemetry where supported; optional network gateway/EmergMesh integration.
- [ ] Disabled by default, local consent/trusted pairing, authentication, revocation; no unauthenticated control. USB disconnect must not block normal boot/local input.
- [ ] Test Switch including Lite and supported chipless/modchip configurations; no BMC dependency.

## EXO-BMC — optional PicoFly/RP2040 extension (P2, non-blocking)

- [ ] Versioned BMC provider interface, no-op provider, capability discovery, short timeouts and explicit opt-in. Software-only mode is fully supported.
- [ ] Profiles: Software-only (default), PicoFly BMC (actual available capabilities), Extended BMC (optional extra hardware).
- [ ] Inventory actual board revisions, available interfaces, electrical connections and power/standby behavior. Do not assume an independent external channel, power control or video access.
- [ ] Evaluate boot logging, independent watchdog/heartbeat, hang detection and bounded recovery requests where supported; preserve original firmware behavior and manual fallback. No reset loops.
- [ ] Evaluate optional reset/power controls, telemetry, independent service transport, authenticated firmware updates and rollback only when physically feasible and safely validated.
- [ ] Keep video encoding/audio and virtual input on Tegra/Exoboot; RP2040 is a low-bandwidth management plane, not a requirement for KVM.
- [ ] Optional EmergMesh gateway with authorization and capability reporting.
- [ ] Test without chip, with unknown/disconnected BMC, supported PicoFly and extended hardware. Core functionality and normal boot must not regress in any case.
- [ ] BMC is not a release gate for Exoboot core; unsupported features are hidden/disabled rather than simulated as available.

## Delivery and acceptance

Independent workstreams. Prioritize preservation of Hekate/Nyx and a software-only baseline; storage and platform can progress in parallel; USB KVM need not wait for PicoFly. Track real hardware evidence separately from simulators. No implementation or hardware modification is implied by this backlog.
