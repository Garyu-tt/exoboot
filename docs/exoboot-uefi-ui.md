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

## R2 first migration slice (issue #121)

- The LVGL tab container is retained internally for native callbacks but its
  horizontal strip is hidden. Eight persistent sidebar routes select pages.
- The 1280x720 shell reserves x=0..239 for navigation, x=240..1279 for the
  content viewport, y=0..63 for the header, y=656..719 for the existing status bar.
- The Boot Menu has four entry actions; power/reload/frame export move to Management,
  emuMMC stays in Virtual Platform and display/input remains in Setup Utility.
- Each service row occupies one line of the content list with adjacent wrapped
  help; the current controls remain bound to the original native callbacks.
- About retains upstream credits without the legacy artwork. Existing wallpaper
  and configuration semantics are retained.

This is a migration slice, not complete Setup Utility parity. Native subdialogs,
parameter registry, selected-item contextual help, generic EFI Boot From File,
and hardware/MEAPI screenshot acceptance remain pending. See issue #121 and
the original reference album: https://imgur.com/a/more-steam-deck-bios-m19Y56D .

## R2 second migration slice: Setup Utility

The setup index now routes to separate Boot Configuration, Power Configuration,
and Display/Input pages, with a stable section ID and explicit parent navigation.
All panels and widgets persist during section changes. Native configuration
callbacks and Save Options remain in charge of state. Boot delay exposes the
documented 0–20 second range with a bounded dropdown. Delay and brightness have
inline +/- buttons using the same native widget values and handlers, so the
existing button-based D-pad path can reach them without a second config state.
The native Interface Settings modal and Auto Boot selector still need migration.
No hardware acceptance is claimed.

## R2 third migration slice: Boot Manager and Auto Boot

A shared picker replaces the old two-column Auto Boot dialog and the limited
8/10-item Boot Manager list. Eight compact rows per page, explicit Previous/Next
buttons, source/type labels, and a current page/entry count are used for both
modes. Immediate launch and setting the default entry are separate actions.
Source-local indices survive pagination and disabled Skrillex entries. The
native launch ABI accepts one byte per index, so the selector bounds each
source to 255 entries and reports truncation. Auto Boot supports explicit
disable and closing without changing the policy. The configured startup mode
and launch-log toggle are retained. Native config files and boot backend are
not rewritten. Physical testing remains necessary. Main configurations must have exactly
one [config] header as the first choice; malformed ordering is rejected
rather than dispatching a potentially wrong index, including for additional entries.

## R2 fourth migration slice: native USB and shared window chrome

The shared native window constructor uses flat, bordered header controls
while preserving its existing geometry and close callbacks for legacy tools.
A reusable compact full-window row primitive replaces the old USB tools
container grid with a single ten-row list: explicit eMMC/emuMMC access mode,
SD read-only and read/write, six eMMC/emuMMC targets, and gamepad. The
existing configured access default and native service callbacks are preserved.
The unsupported touchpad action remains absent. The source-level inventory
checks all nine service callbacks, geometry bounds, and close contracts;
rendering, input and actual storage export still need hardware acceptance.

## R2 fifth migration slice: Storage Manager

Storage Manager exposes SD and eMMC partition managers as separate visible
actions (no hidden long press), Backup, Restore, emuMMC and USB export.
Maintenance contains archive repair, calibration and firmware export; AutoRCM
remains on the persistent page because native callbacks retain its object.
Backup/Restore selectors share a compact row layout with an explicit eMMC/raw
emuMMC target and preserve the native operation enum, battery check, and
physical POWER confirmation before restore. Unsupported partial raw emuMMC
operations are disabled and rejected in the dispatcher. The emuMMC overview
shows configuration, type, sector and paths separately; the native change,
create and migrate callbacks remain available and are disabled on mount failure.
This is UI migration only: partition editing, backup/restore progress windows
and virtual image creation still need migration/qualification. No actual media
writes or device acceptance were performed.

## R2 sixth migration slice: partition layout and hardware overview

The native SD/eMMC partition editor keeps its allocation logic, flash
actions and review/confirmation flow. Compact aligned sliders now have
button-based +/- steps using the native slider callbacks and range limits.
Linux and Android steps skip invalid intermediate sizes. The Android
rejected-size path restores the user allocation rather than the total size.
Hardware Diagnostics prioritizes a read-only System Overview snapshot:
console model, SoC, RCM hardware state, battery charge, voltage and current.
Existing detailed native diagnostic windows remain available; unavailable
fuel-gauge readings are labeled accordingly. This is source-level migration
and does not establish rendering or media-write correctness.

## R2 seventh migration slice: declarative Setup Utility

Seven setting/action descriptors now define stable IDs, section and row,
labels, help, types, risk classes, native configuration pointers, numeric
bounds/steps and native callbacks. The renderer builds Setup Utility from
these descriptors and retains the existing staged boot configuration and
live backlight preview. Boolean labels are formatted from actual state,
not mutated using the legacy fixed-suffix convention. The selected setting
description and risk class are displayed in a dedicated context line on
D-pad focus or button press (including numeric step buttons), without
executing the setting on focus. The binding table is limited to persistent
Setup Utility objects. Touch dragging native sliders does not currently
update the context line; the per-row help remains visible. Full registry
coverage, discard/reset and physical acceptance remain pending.

## R2 eighth migration slice: configuration lifecycle

Setup Utility now snapshots its seven owned persisted fields, detects changes
by comparison, and offers explicit Discard Changes and Load Defaults with
confirmation. Discard restores the live backlight preview and paired autoboot
source/index as well as all visible settings. Defaults are staged, not saved
automatically, and never reset unrelated hardware state. The exit prompt
offers Save / Discard / Keep editing; the dirty baseline is advanced only
after successful saving. The existing main configuration serializer now checks
FatFS write and close errors. This is not an atomic file-replacement mechanism.
Legacy Nyx configuration remains a separate save domain and is not reset by
these actions. Hardware testing remains pending.

## R2 ninth migration slice: interface settings

The old Interface Settings window is removed. Its visible controls now
live in declarative Display/Input and Startup/Data sections. Startup and
backup verification use cycling choice rows. The existing extended-entry
preference is reconnected to the paginated picker (8 or 10 rows).
Theme, clock and native controller export retain their specialist dialogs.
Interface settings still have a separate explicit save domain. Theme reload
is blocked if boot settings are pending and on reported interface save
failure. Both configuration writers check short writes and close errors;
neither is atomic. Interface discard/defaults and visual/device acceptance
remain pending.

## R2 tenth migration slice: recoverable configuration commits

Both config writers now stage to a sibling .tmp file, verify writes, sync
and close, then rotate the canonical file to .bak and publish the stage.
Readers in bootloader, frontend initialization and Boot Manager fall back
to .bak only when the canonical file is missing. The next save recovers
an interrupted rename before modifying storage. Stage files are never
selected for boot. Save Options reports independent Boot and Interface
results and only clears the relevant dirty state on success. The files
are not a joint transaction; FAT metadata/sector corruption and undetected
parser errors are outside this guarantee. The host fault matrix uses a
mock of directory operations, not a real SD power-cut test.

## R2 eleventh migration slice: unified staged changes

The interface save domain now tracks five staged fields (startup screen,
boot list density, verification, clock offset and DST) against its own
saved baseline. Discard restores both domains, including the live clock
offset, DST and brightness previews. Load Defaults stages boot and
interface behavior defaults but deliberately retains the current clock,
theme and unrelated hardware preferences. The exit prompt covers either
dirty domain. The specialized clock dialog drafts DST until Done; Cancel
no longer mutates it. February 29 and resetting a zero offset are fixed.
Theme apply/reload requires both staged domains to be clean. Theme and
clock editor geometry remain native; real input and SD acceptance pending.

## R2 twelfth migration slice: specialist editors

Color Theme now has a compact horizontal palette, aligned hue/RGB rows,
numeric step buttons, native grey/black/custom actions and a separate
live preview of actual menu labels. Step controls call the native slider
callbacks and enforce native ranges. Clock/DST uses five labeled columns
with bounded +/- controls and the existing date validator, first-boot
save and Done/Cancel semantics. The RTC hardware clock is not rewritten.
The preview and field geometry have source-level bounds checks; actual
font metrics, focus and touch rendering require device acceptance.
