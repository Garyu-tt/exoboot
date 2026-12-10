# Exoboot firmware UI

Reference: handheld UEFI Boot Menu / Boot Manager / Setup Utility (Steam Deck), not SteamOS Gaming Mode. The frontend is a replacement, not an Exoboot preview inside Nyx. Reuse the existing LVGL renderer and native capabilities; do not recreate working drivers.

## First slice

Primary boot menu replaces the old home widget tree. Explicit boot-entry mode dispatch removes dependence on button label text. Existing settings, tools, information, payload, emuMMC, power and inventory callbacks remain reachable. Old subpages are temporary migration adapters, not the target visual design. Existing configured boot shortcuts and UMS launch remain supported.

## Target route tree

- Boot Menu: configured targets, additional entries, payloads, boot from supported file, boot order.
- Setup Utility: Main, CPU/DRAM, Power, Display/Input, Storage, USB, Security, Boot, Save/Exit.
- Hardware: SoC, fuses, memory, battery, SD/eMMC, diagnostics.
- Storage: emuMMC, backup/restore, partitions, benchmarks, file tools.
- USB: mass storage, HID, supported host/device services.
- Virtual Platform: image inspection, virtual devices, Skrillex, guest profiles; executable actions only after qualification.
- Maintenance: reload, reboot, power off, recovery, diagnostic export.

## Implementation contract

Keep existing Hekate/Nyx operations and configuration semantics, including explicit boot routes, recovery paths, and destructive-operation confirmations. Keep stock files isolated from the Exoboot update and GUI channel. Do not expose unsupported services as enabled. Preserve the original functional backend and upstream license notices. No second classic shell is required as a product feature.

Use simple reusable list, field, section, focus and confirmation components. Target 1280x720, touch, D-pad/controller and physical-button navigation where supported. Controller focus traversal and visual states must be tested on hardware, not inferred from touch callbacks.

Acceptance: map every legacy operation to a route; run existing CI and firmware build; verify matching payload/GUI on Tegra, touch/controller navigation, SD/USB, power/reload, boot and recovery, then migrate remaining legacy subpages. No assertion of full UEFI compliance, x86 Linux boot, or unimplemented virtual services.

## Obsidian migration R01–R07

Implemented on the Obsidian development branch: independent shell palette, grouped boot routes, EZ overview from native telemetry, advanced settings categories, native tool window chrome, manual recovery page, procedural boot logo, and product-specific About screen with upstream credits. The legacy factory theme pair maps to Obsidian; other saved theme values remain accepted. The shell uses its own fixed palette. Existing LVGL engine, hardware drivers, file paths, and native operations remain in place.

This is a staged migration, not a claim that all inner dialogs have been redesigned. Remaining acceptance: complete CI and firmware build on the final commit, verify framebuffer rotation and text/layout on physical hardware, controller traversal, boot/USB/storage/power operations, and inspect remaining nested dialogs and custom theme preview consistency. Recovery page depends on the GUI; the independent text fallback is the existing recovery console. No guest execution or persistent USB runtime is enabled by these UI changes.

## Shared design tokens (R10)

`bdk/exo_ui_theme.h` is the dependency-free source of the Obsidian RGB palette, native framebuffer ARGB conversion, common row/metric geometry, focus stroke, modal opacity and legacy factory theme identity. The boot logo, LVGL theme, GUI shell and native-tool theme preview consume these tokens. The legacy stored pair remains unchanged. The shell intentionally retains fixed Obsidian identity; custom native-tool colors retain the existing compatibility path. This is a compile-time token layer, not a runtime theme package loader or complete typography/layout engine.

## Visual regression gate (R11)

`python3 tools/check_obsidian_visual.py` checks source-derived button and metric bounds, pairwise overlap and palette contrast. It compiles the actual boot-logo C source on the host with mocked framebuffer, timer and buttons; verifies full and cancelled autoboot timing, pixel bounds and RGB golden hashes. `EXO_VISUAL_ARTIFACTS=visual-frames` exports three PPM reference frames. CI runs this gate alongside route preservation and uploads the frames. This is not a full LVGL screenshot comparison: text, dropdowns, runtime geometry, and physical rotation still need hardware validation.

## Hardware qualification (R12)

The firmware workflow now creates a commit-bound non-flashing test overlay after a successful ARM build, verifies file checksums against that build, runs package unit tests, and publishes the test ZIP and checksum as a separate artifact. See [physical qualification checklist](exoboot-obsidian-hardware.md). A successful build and kit do not count as physical hardware qualification.

## R13 — physical feedback / layout reset

Switch Lite photographs confirmed the R11 frontend boots and all nine old tabs display. They exposed overlapping tabs and About labels, unsupported `%u` in BDK `s_printf`, poor two-column density, and legacy SD-removal modal. R13 keeps the hardware/backend and boot logo but replaces visible tab navigation with a real left sidebar, uses one-column lists, splits storage/maintenance/exit, and replaces the SD-removal modal with native controls. A new build and physical check are required; no other legacy modal is claimed migrated. Prior R11 commit c054e24 remains a rollback point.

## R14 — native power dialogs and packaging repair

R13 compiled successfully (frontend 483285 bytes). Artifact publication failed after compilation because Git rejected repository ownership in the build container. The firmware workflow now uses a per-command safe.directory exception for its exact checkout. The SD-removal, reload, shutdown, reboot destination and DRAM mismatch confirmation use one native top-layer dialog panel, retaining the original power operations, OFW availability checks and DRAM warning. Remaining legacy dialogs are not yet migrated. Physical appearance and controller navigation require new hardware verification.

## R15 — native service lists

USB device services now use a single-column selection page and separate three-row eMMC/raw emuMMC partition screens; the read-only setting and original USB handlers remain intact. Backup and Restore use one list each, with the raw emuMMC toggle and explicit partition selection, preserving button identity, mode and native battery/restore checks. Full-width service rows share one helper with fixed geometry; the original sidebar page width is not used for native windows. Physical layout and nested controller Back still require hardware qualification.

## R16 — Interface settings

The interface settings window now uses one vertical list: color theme, initial screen, extended entries, data verification, clock, and Bluetooth export. Existing config enums, handlers and independent save channel remain unchanged; closing the color theme restores the parent controller Back target. The source-level route gate now recognizes semicolons within quoted C strings instead of misinterpreting them as statement terminators. Hardware validation remains pending.

## R17 — diagnostic section layout

BootROM, SoC/fuse/DRAM/display, eMMC, microSD and battery diagnostics use measured-height vertical sections in the full-width scrollable viewport. Existing label text, recoloring, hardware collection, export and benchmark actions are retained, including the live SD error counter label and wafer graphic. The SD window clears its benchmark label reference on close. The eMMC partition table retains its existing entry limit for buffer safety; full data table restructuring and touch/controller scroll validation remain separate tasks. These are sequential sections with label/value columns, not two independent columns of actions.

## R18 — partition planner

SD and eMMC share a scrollable planner with a single proposed-layout preview, aligned label/slider/value rows, wrapped original warning text and a vertical action list. The values column no longer depends on the changing HOS bar position. Existing slider ranges, allocation logic, partition/flash callbacks, eligibility checks and multi-step destructive-operation confirmations are unchanged. The review action does not directly apply changes. Hardware qualification of scrolling, value alignment, and existing destructive workflows is pending; no partition operations were run.

## R19 — color theme editor

The color editor now uses a scrollable vertical flow with an 18-swatch palette, named hue/RGB sliders, RGB candidate sample, separate background actions and native-tool preview. The existing hue and RGB ranges, on-disk format, custom apply/grey/black handlers and explicit Save & Reload action are retained. An Obsidian default preview action restores the existing factory pair without saving. Swatch styles are static rather than allocated on each opening. Background and accent preview are refreshed together so entering or leaving the factory pair is reflected in both. The sidebar remains fixed Obsidian; custom theme affects native tools, not the entire shell. Hardware appearance remains unverified.
