# Qualification and firmware dependencies — 0.2.0 integration preview

This document describes the current source integration based on isolated merge
`575b521debadb94074cf71643db8207a4ccdf3e0` plus the new shared-interface patch.
It supersedes absolute absence statements from the earlier `fbf9cde…` master
survey. A feature implemented in source is not evidence that the connected
console runs it. New capabilities must be negotiated in the current session.

## F01 — Autonomous recovery remains unqualified; manual updating is explicit

The requested unattended guarantee is console-owned: an unconfirmed boot should
recover within 60 seconds while the PC is disconnected or powered off. Existing
`exoboot/core/nyx_ab_watchdog.h` and the R110/R113 documents do not qualify that
production guarantee. The optional laboratory guard uses 20,000 ms; timer
register observations and a journal with two attempts do not prove independent
recovery from a hung console. A desktop timer cannot supply that guarantee.

The earlier blanket installation prohibition has been superseded by the user's
explicit manual-risk option, implemented in 0.1.1 and carried into this tree.
The application now exposes a typed manual installer with all of these
conditions:

- The risk checkbox is initially unchecked, is not persisted and applies only
  to the validated archive and current authenticated owner session.
- A separate Install action consumes that consent once. Changing the archive,
  session, key or operating mode invalidates it; a failed attempt does not
  preserve consent for automatic retry.
- The package contains a validated Native Nyx image, retained as immutable bytes
  with a verified SHA-256. Safe images and unrelated archive formats cannot use
  this installer.
- Direct USB, the existing owner key, the confirmed running slot, valid image/
  journal evidence, no pending trial and sufficient sequence space are required.
  Guest, offline and gateway sessions cannot install.
- Existing BEGIN/DATA/FINISH stage only the inactive image. PREFLIGHT and A/B
  readbacks prove the candidate and unchanged confirmed slot before ACTIVATE;
  another readback verifies the exact trial-journal transition.
- No reboot, reload, power command or trial confirmation is sent. Unknown
  outcomes retire the session, suppress automatic replay and require an
  explicit reconnect/read before another user decision.

`autonomous_60s_rollback_available` and `production_update_install_available`
remain false qualification markers. They describe a release with proven automatic
recovery, not a blanket prohibition on the explicit manual-risk method.
The checkbox accepts the missing recovery guarantee only; it does not bypass
image, authorization, session or inactive-slot checks.

The result “prepared for manual restart” means the image and trial journal were
read back. It does not mean the new image has booted successfully. Fresh HELLO
clears an interrupted RAM upload through the native admin lifecycle; it does
not undo a completed FINISH or ACTIVATE.

## Remaining dependencies and bounded source support

| ID | Current behavior and limit | What is still required |
|---|---|---|
| F02 — Wi-Fi | The loopback IPMI gateway is supported separately. It is not a resident console network endpoint or Wi-Fi discovery protocol. | A documented authenticated resident endpoint, identity and discovery/lifecycle contract. |
| F03 — Pairing | The app imports an already provisioned owner key and protects its local copy with DPAPI. Guest does not load that credential. | USB-first enrollment, trusted-PC listing/revocation and one-use transfer-token lifecycle. |
| F04 — Boot management | Existing registered setup settings delegate to native owners. Visible routes do not imply a remote boot-profile catalog. | A supported remote profile enumeration/selection contract and acceptance of its owner-specific actions. |
| F05 — Files | No general remote SD directory/file-management service is implemented; reserved mux lanes are not file APIs. | Authorized bounded enumeration, read/write/delete and failure semantics. |
| F06 — Modules | Native linked module registries and the shared module adapter exist. Module projection can reference registered features or aliases without adding global roots. | Dynamic remote module-catalog enumeration and a real manifest/install/remove contract; there is no fabricated inventory. |
| F07 — Telemetry | The newer source exports actual telemetry. Companion requests v1: nine typed measurements with freshness/state validation. | Battery charge percentage, firmware build/semver and additional storage/history mappings remain unavailable to this v1 UI port. Higher upstream schemas are not implicitly mapped. |
| F08 — IPMI | Embedded WebView2 and the new bounded interface broker share the existing gateway's authenticated USB/KVM worker. Direct USB is exclusive. | An operator-running compatible gateway, existing WebView2 Runtime and runtime acceptance of this integration. Companion neither installs nor launches a hidden gateway. |
| F09 — Theme | New source extension `MA_INTERFACE=0x21e` provides negotiation, owner snapshots/events and explicit edits. Old firmware stays Unsupported. The 30-field schema is bounded by the owner's supported mask and each renderer's applied subset. | The matching firmware patch installed and negotiated, completed integration acceptance and recorded physical behavior. Unimplemented font/wallpaper/metric effects cannot be inferred from schema presence. |
| F10 — Zephyr OS host | The adapter reuses R07 lifecycle/capabilities and R08 IRIS composition. The executable host requires `--synthetic-host`. | Actual running-OS input/focus arbitration, stable frame/presentation binding and concrete OS providers. No installed Horizon/Switch overlay is claimed. |

See [FIRMWARE_CONTRACTS.md](FIRMWARE_CONTRACTS.md),
[TELEMETRY_CONTRACT.md](TELEMETRY_CONTRACT.md),
[CONSOLE_THEME_CONTRACT.md](CONSOLE_THEME_CONTRACT.md) and
[ZEPHYR_RUNTIME_INTEGRATION.md](ZEPHYR_RUNTIME_INTEGRATION.md) for exact source
paths and boundaries. The shared schema, registry and wire operations do not
remove provider permission, supported-field, local-only or OS-running checks.

## Theme and ownership qualification

The integration has one serialized console theme owner. Companion/browser
replicas are observations bound to the active host session and owner epoch.
They cannot persist a second authoritative copy or mark an unreceived palette
Synced. Disconnection, mode/key replacement or an unavailable provider invalidates
the observation. Old firmware is not probed with arbitrary guessed operations;
the documented new PROBE is used only through the owner-authenticated adapter.

Preview changes live values without writing storage. Save persists before
publishing success; Cancel restores saved values without storage I/O; Restore
requires the owner's previous saved configuration and no active editor. CAS,
origin/transaction checks, bounded events, gap resynchronization and the 30-second
preview lease arbitrate concurrent editors. That editing lease is unrelated to
the missing 60-second boot-recovery guarantee.

Typography is not yet a shared font asset. Companion uses Segoe UI through
DirectWrite/GDI. The upstream `bdk/libs/lvgl/lv_fonts/interui_20.c` and
`interui_30.c` are bitmap descriptors derived from
`Inter-UI-Regular-stretched.ttf`, limited to U+0020..U+007E; the repository has
no source TTF/OTF/WOFF for that face. The shared font-resource value is reserved
as built-in 0, and the desktop applied mask does not support font replacement.
Russian text uses the desktop's actual supported font/fallback path. Original
icons and palette provenance do not imply a completed font port or identical
text rendering across platforms.

The current Nyx renderer advertises its applied color/legacy/dark subset.
Companion's renderer applies its documented color/dark/graph/motion subset.
An unsupported field stays unavailable even though it has a position in the
30-field schema. Local light/system appearance and source-derived Obsidian colors
are not measured console configuration. Poll intervals in source are scheduling
choices; no physical end-to-end latency of 100 ms has been demonstrated.

## Acceptance and evidence

At this documentation checkpoint, the new 0.2.0 source is still before its
completed R20/build/runtime gates. Synthetic tests have been written; they must
be compiled and executed only after review. Historical 0.1.1/build06 receipts
remain useful for unchanged components but do not qualify the new three-column
layout, gateway broker, firmware owner glue or shared-interface behavior.

The owner reports that the required firmware version has already been flashed.
Its exact commit is currently unknown. Physical Switch acceptance for this task
is **NOT_RUN**: no device flash, reboot, recovery timing, boot confirmation or
live theme/telemetry result is claimed. Normal development does not automatically
flash a physical console.

ZIP CRC/SHA-256 and the embedded checksum manifest verify consistency of the
selected bytes, not a trusted publisher signature. Native profile checks do not
constitute authentication of the publisher or a proof of all hardware
compatibility. USB HMAC authenticates requests with the existing owner key;
replies retain the upstream CRC-only integrity model and are not encrypted or
cryptographically peer-authenticated.

The application uses no Qt, Python, Node.js or Electron runtime. Python in this
source tree prepares server dependencies and synthetic fixtures; the optional
existing upstream gateway is a separate operator-managed process. A WebView2
Runtime remains an existing prerequisite for the embedded page. Source and
runtime receipts belong to their exact reviewed digest and binary hash.
