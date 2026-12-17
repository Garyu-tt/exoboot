# Progress

## Current visual R02 — 2026-12-17

This section supersedes the historical raster-mask/four-folder UI descriptions
below. It uses the original R01 vector geometry, common semantic palette, five
full-height roots, three columns, Home branding and the four-group Zephyr drawer.
Existing backend/service code is unchanged in the visual lane.

Exact R20 input digest:
`ad091a7f60efbe5c065c1b88f4d20ed27a0c5ef546a5f486867064341b3a9fd0`.
Two clean server builds produced identical output for all eight executables.
`ExobootCompanion.exe` is 1,814,528 bytes, SHA-256
`cf8d7fa114d6ba2a963bef6f247bc4a3f771d37c3cf924c535576335a8e7cedf`.

The new binary ran on Windows in the explicitly isolated `VisualR02` offline
profile. Six terminating synthetic suites returned exit 0: Protocol 910;
Package 4 accepted / 12 rejected / 512 boundary cases; SharedUi 3024; Telemetry
299; Gateway 62; Zephyr 1354. Actual images cover RU/EN, light/dark, the 950×675
window at the observed 120 DPI and the four-section shade. Native keyboard Tab
reveals a control below the viewport; F6 moves between the three columns.
The failed UIA SetFocus-only harness seed is retained separately, not reported
as successful product interaction. Final detailed Windows scope/cleanup is in
the R02 desktop receipt. No physical Switch action was performed.

Historical evidence below identifies its own older source and binary and does
not override these current R02 results or the remaining provider dependencies.

## Current target — common interface 0.2.0, 2026-12-17

The later entries in this section supersede the historical baseline descriptions
below. No new application compilation has begun before the refreshed R20 gate.

- Isolated firmware merge `575b521debadb94074cf71643db8207a4ccdf3e0` retains both
  the current five-root UI `46b741f4…` and ASMODEUS integration `b5d8e78b…`.
  Active Exoboot/Skrillex worktrees remain outside this task.
- Canonical shared C registry/router, owner adapters, 30-field theme model,
  versioned delta protocol, setup descriptors and Zephyr runtime adapter are
  saved in `shared/exo_ui/`. All thirteen files were independently compared
  byte-for-byte with the isolated firmware mirror; receipt:
  `review/SHARED_SOURCE_IDENTITY.json`.
- Native Companion source now uses the actual five Exoboot roots, three columns,
  current original icons, hierarchical lists, custom compact chrome and original
  theme presets. RU/EN guides describe the implemented interaction model.
- Original setup values are bound to Nyx's existing callbacks and storage.
  Theme persistence uses the existing recoverable nyx.ini file transaction;
  it does not claim FAT directory writes are power-loss atomic.
- The original Zephyr R07/R08 sources provide lifecycle, module descriptors,
  capability observations and CPU composition contracts. The new executable
  adapter/harness reuses them. A production OS display/input/service binding
  was not found and is recorded as a remaining dependency, not a working overlay.
- Independent review fixed alias cycles/context spoofing, malformed replica
  transitions, same-version snapshot contradictions and lease renewal on errors.
  Native drafts now remain intact on owner conflicts. Success counters advance
  only after a correlated own reply, including a legitimate no-op parameter edit.
- USB removal after mutation submission and missing/malformed gateway receipts
  produce an indeterminate outcome, stop automatic reconnect and never replay
  the write. Preparation/HMAC failures before submission remain distinct.
- The actual existing telemetry-v1 contract is integrated. Synthetic parser
  tests are written; no current physical telemetry values are claimed.
- Shared IPMI worker and native Nyx route integration are receiving their final
  source review. The new core/telemetry/Zephyr tests have not yet been executed.

### R20 completed for the shared integration

- Nyx now uses the canonical registry/router with original tab IDs and handlers,
  five roots, five reusable middle rows and a right context viewport. Native
  formatting, touch paging, D-pad horizontal reachability, tab-load reentrancy,
  palette scroll preservation and theme cleanup lifetime findings are closed.
- Gateway requests are bound to the observed USB worker epoch before queue
  admission. Exact reply/session validation and no-replay behavior have both
  independent source reviews and saved native/Python/browser test fixtures.
- Firmware implementation saved as commit
  `1d6385f7384d5d39d0cba52dab482c1d71268a11`; full source manifest is retained.
- Aggregate R20 source review is complete. Compilation and current test runs
  are the next gates; no source inspection is represented as executed acceptance.
- Pinned ARM tool extraction completed with layer hashes verified, 2277 regular
  files. No system installation or compiler invocation was part of extraction.

### Urgent updater delivered; owner already flashed

- Urgent implementation was isolated in `companion/urgent-manual-update-20261217`
  (code `8bb8a58`, evidence `4d97c77`) so the broader integration remained saved.
- R20-approved source digest:
  `c48309418d2279736d072a160900129581b5d8c2965e9b42e9bc250656c3a665`.
- Two clean server builds produced byte-identical 1,613,312-byte EXEs:
  `d2de06cf338fc0499de56d9eb380e1f29fd0674daf07cf4086bc4e8a7a9f69f6`.
- Real Windows tests: protocol 910 checks; package 4 accepted / 12 rejected /
  512 malformed-boundary inputs; offline risk-checkbox, RU/EN, Guest, ZIP
  replacement/revalidation and relaunch-reset flows. Exact receipts remain in
  the urgent worktree's `review/URGENT_UPDATE_WINDOWS_QA.md`.
- EXE, binary ZIP, source ZIP, Russian guide and validation report are saved in
  Library and the verified EXE is in the owner's dedicated Downloads directory.
  No compiler/SDK was installed on that laptop.
- The owner then reported: “Мы уже прошили на нужную версию”. This is recorded
  as owner information. Exact build/commit has been requested asynchronously;
  physical flashing, boot, rollback and live theme latency remain NOT_RUN by
  this agent. The manual-risk implementation is now ported into the main source.

### Source recovery and compilation rule

- The pre-urgent shared source checkpoint is saved locally, on mirbi-linux and
  in Library, SHA-256
  `1605a7989cb7c96fe60f0cff58c37ff670aa4d0db0aea8b649920555c6aa7c2e`.
- The current R20 digest intentionally differs from the old approved source.
  No compiler is invoked until the refreshed review covers the completed delta.
- The server still has no system compiler, make or devkitARM. Pinned tools from
  the exact upstream CI image are being extracted into this project's deps
  directory for later firmware compilation, without package installation,
  container runtime, remount or changes to any active project.

## 2026-12-17 — implementation session

- Confirmed Yoda Bridge reaches Debian 13 mirbi-linux.
- Observed root read-only and a writable `/srv/mirbi/memory` binding; verified a
  new isolated workspace write. Did not remount anything or alter other projects.
- Isolated server root: `/srv/mirbi/memory/projects/exoboot-companion-20261217-3eb8805d`.
- Cloned the firmware reference without editing it; pinned its commit.
- R00 filename and broader Library searches returned no matches. Laptop SSH
  connection timed out. Requested archive location while independent work proceeds.
- Identified real USB/MEAPI contracts and the missing qualified autonomous
  60-second rollback. Disabled update mutation at API and UI levels.
- Wrote native application model, service queue, package parser, build gate,
  pinned dependency bootstrap and user-facing integration states.
- UI, WinUSB and Windows services were implemented in parallel in separate
  owned files. The native shell contains all twelve sections, real available
  MEAPI reads, explicit missing-contract states, themes, RU/EN, native controls,
  accessibility names, DPI handling, tray and diagnostics.
- Independent reviews covered backend, UI, platform/WebView and root integration.
  Findings were corrected and reread before the R20 content digest was recorded.
- A Windows host was found through Desktop Alsalibi after Yoda laptop SSH failed.
  The existing WebView2 Runtime is present; no dependency was installed on the
  laptop. Windows execution remains a subsequent gate until the EXE is built.
- Compilation has not been started at this source-review checkpoint.

The Linux dependency bootstrap downloads/extracts into this project's directory
only. It does not install packages or run a compiler.

## R21 and offline validation

- Started application compilation only after the complete R20 source gate.
- Corrected initial syntax/include and Win32 `int`/`LONG` integration findings.
  The pinned WebView2 SDK also needs a case-compatible EventToken header include
  on the Linux filesystem; the original SDK bytes are preserved.
- Actual protocol tests passed 598 checks with ASan/UBSan. Archive tests passed
  four valid fixtures, twelve rejection fixtures and 512 small malformed inputs.
  LeakSanitizer is unsupported under this executor's ptrace environment; it was
  disabled explicitly and no leak-detection result is claimed.
- Both cross-compiled test EXEs also ran on real Windows x64 with exit code 0
  and the same results after hash-verified transfer. No laptop build tools were
  installed. Main application runtime acceptance follows its successful link.

## Baseline build and real Windows findings

- The baseline EXE linked successfully on mirbi-linux after R20 review. A second
  clean build in a separate source directory produced the same 1,482,752-byte
  binary and SHA-256 `677c4d5778fde97d4b05492607d061cbf2e3aa1e324badd174a4dd4a83ba2edb`.
  This hash identifies the baseline only, not the subsequent visual revision.
- PE inspection confirmed Windows AMD64 GUI, ASLR/NX, deterministic timestamp,
  native imports and no application dependency on Qt/Python/Node/Electron.
- Windows launch exposed an empty window caption and owner-drawn button UIA
  limitations. The fixes preserve default WM_NCCREATE processing and native
  push-button semantics with NM_CUSTOMDRAW styling.
- A baseline session recorded a USB connection whose initiating action could
  not be attributed. The process was closed, evidence retained, and physical
  acceptance was not claimed. Subsequent GUI checks use process-only `--offline`,
  blocking USB discovery/open/reconnect even when a saved device path exists.

## Latest user direction: upstream appearance, hierarchy and theme

- Replaced handmade glyphs with 18 real source-derived alpha masks: matching Nyx
  symbols, the supplied bitmap icons, and Exoboot's exact double-chevron geometry.
  The official Nyx 1.9.5 resource pack matches all four pinned Exoboot symbol-font
  descriptor files byte-for-byte. Asset provenance and SHA-256 values are saved.
- Applied the actual Obsidian tokens from `bdk/exo_ui_theme.h`. Light appearance
  is explicitly a Companion adaptation. New profiles default to Obsidian.
- Grouped twelve pages into System, Platform, Administration and Companion.
  Folder contents include Back and never exceed five navigation entries.
- Added persisted console-theme preference, explicit sync states, session epoch
  and a typed palette integration model. A remote palette can be displayed only
  for a connected matching session with valid values. Current MEAPI has no theme
  getter (F09), so it cannot claim Synced. Firmware research and the future
  read-only contract proposal are recorded in `docs/CONSOLE_THEME_CONTRACT.md`.
- All visual and service changes require their reviewed source digest before the
  next server build; no compiler is run against an unreviewed implementation.

## Reviewed visual build and separate-profile acceptance

- Build attempt 05 passed on mirbi-linux: 1,573,888 bytes, SHA-256
  `8897b256bce450202cdd07fdcab6f39872b409eddfdaaed0c4a39775f027c7f0`.
  It contains the actual upstream assets and grouped navigation.
- Windows preflight found a new, already running process using the older binary.
  This task did not launch or close that process. To avoid shared-profile writes,
  GUI acceptance now uses a dedicated named offline profile. The normal profile
  and its running process remain independent. Windows autostart mutation is also
  blocked in offline mode. This concrete delta receives a fresh review/build.

## Owner-requested guest checkbox

- Added Guest mode inside Connections without changing the navigation hierarchy.
  The service permits public USB PING/STATUS and local package/diagnostic work,
  while skipping owner-key loading and rejecting key import/removal, autostart
  changes and the management WebView gateway.
- Guest device selection is session-only and never replaces the saved owner
  device. Automatic reconnect is suppressed in guest mode. Mode transitions
  cancel pending USB I/O, close the WebView, retire the transport/authorization
  session and require another explicit device selection.
- The transition flag blocks reopening the gateway and queued credential actions
  until the serial worker finishes mode changes. Invalid saved settings force
  guest mode before any credential lookup or loading. The guest preference itself
  is persisted; local settings and the operation journal are not an incognito mode.

## Build 06 and current Windows acceptance

- Reviewed Guest/profile source commit: `1607c3f`; R20 source digest
  `0fa0e2091da9ca2633dac072056c341b437852a6435c16ec4d81e0fb73b65476`.
- Server build 06 passed without compiler warnings. The EXE is 1,583,616 bytes,
  SHA-256 `56b3db7413b76d01d011097fd0af6464608c739bbbab9f0553437a5a6af70fb4`.
  A separate clean source directory reproduced the exact bytes and hash.
- That binary launched on Windows with both offline/profile flags verified.
  Caption is correct; native rendering at the actual 120 DPI was captured from
  only the test process's unobscured window. The normal running instance and
  its profile are outside the test.
- UIA initially returned generic Pane controls because the PowerShell client's
  standard proxy auto-registration failed. The exact exception and a successful
  second registration of 40 providers in the same client process are retained.
  The unchanged build then exposed real Button/Invoke/focus properties. This
  corrects the initial attribution: Pane-only results alone did not establish
  an application accessibility defect. See `review/UIA_HARNESS_FINDING.md`.

## Owner revision: three permanent columns

- The owner replaced the earlier four-root drilldown layout with three permanent
  columns and exactly five large full-height root sections. The middle column
  contains pages and contextual switches; the right column owns the functional
  content. The interaction limit remains five, including quick switches.
- The native UI is being updated against `docs/THREE_COLUMN_LAYOUT.md`; gradients,
  depth, rounded surfaces and larger authentic artwork replace the flat initial
  treatment while preserving source icons and the Exoboot color roles.
- Added the real CHARGE and SD glyphs to the existing generated atlas. All earlier
  eighteen masks and the original ICO remain byte-identical; the atlas now holds
  twenty masks. No asset is substituted with a newly drawn imitation.
- Build 06 remains the functional baseline while the new UI is implemented and
  reviewed. Its Guest checkbox persistence, valid/rejected ZIP workflow and
  disabled Install action, and UTF-8 diagnostics export to a Cyrillic path have
  been observed on Windows. Those observations do not yet qualify the new layout.
