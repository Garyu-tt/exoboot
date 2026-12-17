# Exoboot Companion 0.2.0 — integration preview

Native Windows x64 application: C++20, Win32, Direct2D/DirectWrite and embedded
WebView2. The installed application has no Qt, Python, Electron or Node.js
runtime dependency.

**This tree is an integration preview, not a hardware-qualified release.** It
combines the current Exoboot interface, a shared C registry/router and a new
negotiated theme/parameter extension. Visual R02 completed exact-source R20 review
and two byte-identical server builds. The new EXE was exercised in a separate
offline Windows profile; its current scope is recorded in `review/`.
Results for the separately completed `0.1.1-manual-update` release are historical
receipts for that binary; they do not qualify this changed integration.

The firmware source base is the isolated merge
`575b521debadb94074cf71643db8207a4ccdf3e0`, retaining the five-root UI branch
`46b741f4f51efd6525c22e1aa53caa2538a34815` and ASMODEUS/Zephyr branch
`b5d8e78b9165b5c0f2d339a3a222ab21d375ded6`. The new shared-interface patch is
additional source, not an existing capability implied by that merge hash.
The original `fbf9cde4ddf26039fd1df3af3aa38d9f5fca9781` master research remains
useful historical provenance but is not the current integration target.

The owner reports having flashed the required version. Its exact installed
commit has not been supplied, and this task has not performed physical Switch
acceptance. Neither that report nor a source-version string substitutes for
capability negotiation or a recorded hardware test.

## Interface and common ownership

The desktop presentation uses three permanent columns: the main sections,
the current hierarchy and the selected detail. The five Exoboot roots come from
the current upstream structure:

| Root | Scope |
|---|---|
| Home / Главная | Dashboard and current connection observations |
| Boot / Загрузка | Boot-related views, profiles and A/B state |
| Device / Устройство | Hardware, storage, diagnostics and power views |
| Connections / Подключения | USB, connectivity, MEAPI and embedded IPMI |
| Settings / Настройки | System Setup, security, maintenance and Companion preferences |

The common catalog and router in [shared/exo_ui](shared/exo_ui/core.h) own
canonical routes, selection, scroll and remembered shell contexts. Lists are
presented in pages of at most five entries; registering a module does not create
a sixth root. Native Nyx, Companion and the Zephyr adapter use the same
functional definitions and delegate parameter changes to their existing owners.
They do not create parallel hardware-setting implementations.

The current Zephyr presentation has four groups: System, Modules, Connections
and Settings. Inside Companion it is a top drawer over the existing three-column
shell. The recursive Exoboot entry is excluded from this presentation. Underlying
compatibility route/model IDs remain owned by the common core; closing the drawer
restores the same view. The running-OS host retains its separate right-side
Capture + HOME contract and still requires a real OS adapter.

RU/EN strings, per-monitor DPI, local light/dark/system appearance, the upstream
Exoboot icon assets and double-chevron identity remain part of the native UI.
Asset provenance is recorded in [resources/upstream/README.md](resources/upstream/README.md).
R02 vectors are imported with individual hashes in
`third_party/exoboot_ui/SOURCE_MANIFEST.json` and share the canonical D2D painter.
Current Windows evidence identifies the exact new binary; old four-folder
screenshots are not acceptance evidence for this version.

## Implemented source paths

| Area | Current integration |
|---|---|
| Connection | Explicit WinUSB discovery/selection, exclusive USB session ownership, strict MEAPI framing, background I/O and controlled reconnect |
| Owner/Guest modes | Existing provisioned owner key stored with DPAPI; Guest permits explicit public PING/STATUS sessions without loading an owner key, remembering a guest device or automatically reconnecting |
| Dashboard and diagnostics | Actual PING/STATUS observations, owner A/B reads, measured USB poll duration and the existing authenticated telemetry v1 snapshot |
| Shared theme | New `MA_INTERFACE=0x21e` source extension, negotiated schema/capabilities, one console owner and session-bound replicas, 30 schema fields, supported-field masks, Preview/Save/Cancel/Restore, CAS and versioned events |
| Shared parameters | Typed reads/changes for known registered descriptors, delegated to the corresponding firmware owner; local-only and unavailable provider controls remain gated |
| Updates | Verified overlay ZIP and an explicit manual-risk Native Nyx update path carried forward from 0.1.1; inactive-slot staging and journal readback, without reboot or trial confirmation |
| IPMI | WebView2 embeds the operator's existing loopback gateway; the interface broker shares that gateway's authenticated USB worker rather than opening a competing USB session |
| Local services | Operation history, notifications, diagnostics export, tray, settings persistence and user-controlled Windows autostart |
| Zephyr | Adapter to the actual R07 lifecycle/R08 compositor contracts and an explicitly synthetic host executable; no installed running-OS binding is claimed |

Telemetry v1 includes SoC/PCB temperatures, battery voltage/current/net power,
UI work time and CPU/system/EMC clocks. It does **not** export battery charge
percentage or firmware semver. Missing or stale samples remain unavailable.
See [TELEMETRY_CONTRACT.md](docs/TELEMETRY_CONTRACT.md).

The theme extension is new code in this integration. Old firmware without it
reports Unsupported and keeps the selected local appearance. A successful USB
HELLO, INFO route, static Obsidian palette or screenshot cannot establish theme
synchronization. The console advertises which of the 30 fields its renderer
supports; Companion does not claim identical rendering for unsupported fonts,
wallpaper, opacity or layout metrics. See the
[theme contract](docs/CONSOLE_THEME_CONTRACT.md).

## Manual update boundary

The risk checkbox starts unchecked and is not a stored preference. Consent is
bound to the verified archive and current owner session, consumed by one explicit
Install action, and cleared when the archive or session changes. Guest, offline
and gateway modes cannot perform this update.

Only the validated Native `bootloader/sys/exoboot-nyx.bin` is sent through the
existing BEGIN/DATA/FINISH/PREFLIGHT/ACTIVATE contract. The confirmed slot must
remain unchanged; the client verifies the inactive image and resulting trial
journal. The main payload, NAND and modchip are not updated by this path.
Companion does not reboot the console or confirm its trial boot. An uncertain
outcome retires the session and is never automatically replayed.

**Autonomous rollback within 60 seconds is still not qualified.** The user's
explicit manual-risk choice permits the existing inactive-slot operation; it
does not create a recovery guarantee. See [LIMITATIONS](docs/LIMITATIONS.md) and
[firmware update details](docs/FIRMWARE_CONTRACTS.md#manual-native-ab-update).

## Known integration limits

A production resident Wi-Fi management/discovery endpoint, USB-first enrollment
and one-time pairing tokens, general remote SD-file operations and a dynamic
remote module-catalog enumeration contract are still absent. Native linked
module registries do exist; they are distinct from a remote inventory/install
service. Boot settings already owned by firmware may be exposed through their
registered providers, but that does not create a remote boot-profile catalog.

The Zephyr adapter reuses the real portable contracts. The actual running-OS
input/focus, framebuffer/presentation and service-provider binding is not in this
repository. The synthetic host is not an installed Switch sysmodule. See
[ZEPHYR_RUNTIME_INTEGRATION.md](docs/ZEPHYR_RUNTIME_INTEGRATION.md).
No end-to-end 100 ms response guarantee or physical-device result is claimed.

## Isolated UI validation

```powershell
.\ExobootCompanion.exe --offline --offline-profile integration-qa
```

`--offline` disables USB discovery, opens, reconnect, owner-key loading/import/
removal and management-gateway sessions for this process. The optional profile
name contains 1–64 ASCII letters, digits or hyphens and requires `--offline`.
It isolates settings, history and WebView data under
`%LOCALAPPDATA%\ExobootCompanion-QA-integration-qa` and cannot change Windows
autostart registration. The normal profile and another running instance need
not be closed or modified.

A separately running gateway is its own process. An embedded web page can still
reach whatever service the operator opens, so UI acceptance uses only its own
clearly labeled synthetic loopback page. Local ZIP validation and diagnostics
export are available without console writes.

## Reproducible server build

Build on mirbi-linux in an isolated directory, after the reviewed source digest
is recorded. Do not install compilers or SDKs on the owner's laptop. Python is a
Linux preparation/test tool here, not an application runtime:

```sh
python3 scripts/bootstrap_server.py --deps /path/to/isolated/deps
python3 scripts/review_gate.py --check
EXO_DEPS=/path/to/isolated/deps sh scripts/build_server.sh
```

The R20 content digest must match before CMake invokes a compiler. Source changes
require renewed review. Dependencies are pinned in `DEPENDENCIES.lock.json`.
Expected Windows output after the gate is `dist/ExobootCompanion.exe`, with the
official WebView2 loader embedded and no loose application DLLs. The existing
Microsoft WebView2 Evergreen Runtime is required for embedded IPMI and is not
automatically installed. The source firmware extension needs its own reviewed
firmware build; building Companion alone does not add it to a console.

Use the current reports in [review/VISUAL_R02_R20.md](review/VISUAL_R02_R20.md),
[review/R02-reproducibility.json](review/R02-reproducibility.json),
[PROGRESS.md](PROGRESS.md) and [ROADMAP.md](ROADMAP.md) for acceptance status.

## Documentation

- [Русское руководство](docs/USER_GUIDE_RU.md)
- [English guide](docs/USER_GUIDE_EN.md)
- [Firmware contracts and source provenance](docs/FIRMWARE_CONTRACTS.md)
- [Console theme schema and ownership](docs/CONSOLE_THEME_CONTRACT.md)
- [Qualification and limitations](docs/LIMITATIONS.md)
- [Original R00 provenance](docs/R00_PROVENANCE.md)
