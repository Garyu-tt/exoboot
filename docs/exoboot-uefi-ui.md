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
