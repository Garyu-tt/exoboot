# R20 — common-interface integration source review

Date: 2026-12-17. Disposition: **APPROVED FOR ISOLATED PREVIEW BUILD AND OFFLINE VALIDATION**.
This supersedes the historical baseline report, preserved as `R20_BASELINE_REVIEW.md`.
It is a source-review decision, not a claim that the new binary, firmware image,
physical console or 100 ms synchronization target has passed acceptance.

## Source boundaries

The Companion source is on its task-owned `companion/native-20261217` branch.
The isolated firmware integration is commit
`1d6385f7384d5d39d0cba52dab482c1d71268a11`, based on the two-parent merge
`575b521debadb94074cf71643db8207a4ccdf3e0`. `FIRMWARE_SOURCE_MANIFEST.json`
records all 1603 source files and tree digest
`fbab9ebe96dc8740b5bfe19e5c0187faba72534485956e795a2d7ed133b4eba2`.
No active Exoboot/Skrillex worktree is used as an edit or build destination.

The canonical C implementation is `shared/exo_ui`: registry, module/feature
contracts, setup catalog, router, theme owner/replica, wire codec and Zephyr
adapter. A final read-only comparison confirmed all thirteen firmware mirror
files are byte-identical. Original runtime headers are vendored unchanged with
upstream paths/hashes. Current original icon and palette source provenance is
retained. No alternate hardware-setting implementation or independent replica
storage is introduced into the desktop renderer.

## Completed implementation scope reviewed

- Win32/D2D/DWrite desktop renderer, five canonical roots, three columns,
  original unboxed icons, custom caption, RU/EN, DPI, native editing/accessibility,
  keyboard/XInput, bounded middle hierarchy, local preferences, Guest and tray.
- Serial asynchronous services, actual USB/HMAC MEAPI framing, telemetry-v1
  decoding, diagnostics, archive validation and single-use manual Native A/B
  update consent. The urgent updater implementation is preserved; new source
  execution still needs its own receipts.
- Common versioned feature ownership, validation, environment/capability/
  permission gates; canonical context aliases, bounded history, selected child,
  scroll, and compatible navigation serialization. Modules use the common
  registry rather than modifying global navigation code.
- Shared 30-field theme schema, explicit renderer support masks, one owner,
  compare-and-swap, request deduplication, bounded event ring and editor lease,
  Preview/Save/Cancel/Restore and authoritative reconnect snapshots. Persist
  errors do not publish success. FAT save is a recoverable file transaction,
  not a claim of power-loss atomic directory replacement.
- Nyx owner bindings reuse original setup callbacks and Theme Editor. The
  canonical native presenter retains existing tab IDs/tools/confirmations and
  displays unknown OS functionality as unavailable. Original forms preserve
  their logical width inside the right viewport with bounded scrolling.
- Zephyr adapter uses the original lifecycle, capability and CPU composition
  contracts. Its explicitly synthetic host exercises that adapter, not an
  installed OS compositor or Switch sysmodule.
- WebView2 remains embedded. The negotiated new shared-interface extension
  `0x21e` is implemented in the isolated firmware source. The existing Python
  IPMI worker alone signs/sends USB requests; a bounded HTTP broker and browser
  theme replica share it. This is not an invented claim about installed firmware.

## Review evidence and corrected findings

Independent and cross-component records:

- `SHARED_CORE_SOURCE_REVIEW.md`, `SHARED_CORE_SOURCE_FREEZE.json` and
  `SHARED_SOURCE_IDENTITY.json`.
- `SHARED_UI_SOURCE_REVIEW.md`, `SERVICE_INTEGRATION_PEER_REVIEW.md`,
  `BUILD_INTEGRATION_PEER_REVIEW.md` and `ROOT_SHARED_INTEGRATION_REVIEW.md`.
- `GATEWAY_EPOCH_SOURCE_REVIEW.md` and `GATEWAY_FIXTURE_PEER_REVIEW.md`.
- `NATIVE_NAVIGATION_SOURCE_REVIEW.md` and
  `NATIVE_THEME_LIFECYCLE_PEER_REVIEW.md`.

Closed findings include transactional registry admission/alias cycles, spoofed
contexts, invalid theme transitions and unchanged-version contradictions,
lease renewal before complete request validation, provider success metadata,
Zephyr descriptor lifetime/overlap, UI draft consumption after a foreign change,
physical caption hit testing, USB removal after submitted mutation, exact
own-write receipt correlation, browser capability-bit negotiation, and gateway
USB epoch binding before queue admission. Errors after submission are not
silently retried or treated as proof that nothing happened.

Native review closed unbounded formatting, signed-number truncation, negative
scroll, touch reachability, tab-load reentrancy, allocation fallback, long-label
layout, palette-induced scroll-width reset and horizontal gamepad reachability.
The final lifecycle finding was corrected before this approval: LVGL has already
freed children at CLEANUP, so the dying detail entry and close pointer are now
retired before theme cancellation may synchronously render. The exact corrected
`gui.c` SHA is
`e58a067c51199f765c28558a7da580732dc2e9ba54168909808939dbaf015d78`.
Both root and an independent reviewer reread that callback chain.

The CMake check still precedes `project()` and compiler probes. The digest now
covers shared source, tools and pinned original runtime headers. Server
bootstrap/extraction is scoped to this project's directory and verifies pinned
bytes. The Windows offline runner checks exact manifest hashes, drains both
pipes asynchronously and bounds cleanup to its own child identity. Source
`git diff --check` is clean in both repositories.

## Explicit dependencies and acceptance limits

Missing owner APIs remain visible integration dependencies: Wi-Fi discovery,
new pairing enrollment/tokens, boot-profile activation, SD filesystem and
remote module inventory/installation. They are not successful stub operations.
The original repository has no production Zephyr OS frame/input/service binding;
this task does not claim to have installed one. Desktop Segoe UI remains a
renderer fallback because the source only supplies ASCII Inter UI bitmap fonts,
not a reusable Unicode outline font. Unsupported theme properties remain marked
as unsupported by each renderer.

Autonomous 60-second boot recovery is not hardware-qualified. The user-requested
manual-risk checkbox permits only the reviewed native inactive-slot update path
with unchanged integrity, compatibility, authorization and preflight checks.
It is unchecked by default, bound to archive/session and consumed by one attempt.
No automatic flashing, reboot, trial confirmation, remote ABORT or mutation replay
is authorized by this review.

The owner reported that the console was already flashed. Its exact installed
revision is unknown here; no new extension or live synchronization is inferred.
R00 archive verification remains blocked because that input was not located.
These limits prevent final full-platform release acceptance, not independent
implementation and offline validation of the reviewed source.

## Execution authorized after the digest is recorded

Build the Windows x64 application/tests on mirbi-linux with the pinned isolated
LLVM-MinGW/CMake/Ninja/WebView2 dependencies. Build the reviewed Nyx source with
the private devkitARM/make extraction, without deploying the result. Run the
scoped synthetic Python/JavaScript regressions and manifest-verified Windows
tests. Perform offline visual/interaction checks in a unique QA profile, then
compare a second clean Windows build for reproducibility.

At this approval point the new compilation and test execution are NOT_RUN.
Record actual commands, exit codes, binary hashes and observations separately.
Any compiler/runtime correction requires review of that change and a refreshed
source digest before recompilation. Physical Switch/OS/KVM acceptance remains a
separate operation and is never inferred from an offline fixture.

## Reviewed ARM build compatibility addendum

The first isolated Nyx build exposed BDK callback typedef incompatibility under
devkitARM GCC 16.1.0. Exactly three files/five lines were corrected and reread by
root and an independent reviewer before recompilation: native callback types
match u32/u8, printf uses an unsigned argument, and the enum-count assertion has
explicit unsigned operands. Portable core, wire ABI and Windows source did not
change. See NYX_ARM_TYPE_COMPAT_REVIEW.md and NYX_COMPILER_COMPAT_PEER_REVIEW.md.

Current approved firmware commit: `bca185830209e568a391a340df73c5f7723ab800`; source tree SHA-256:
`da259d22f55c2fe007f5f2e57ce082ea9401fbc4f78380af90ec33115f823483`. The original build manifest is retained separately.
The Companion source digest remains unchanged.

The subsequent native build exposed the public USB header depending on a lab-only
stddef include. Moving that existing include outside the lab condition makes
the shared callback declaration self-contained in every profile. Root reread
the two-line conditional removal before recompilation; the wire contract is
unchanged. Current firmware commit `88caf8a684a0e04f5938b4895a2f1224573c8318`,
tree SHA-256 `1cbb4162ba9166a3821ded8d6a94631bdc24c3ad43e159f6a23ff0aec07fde2b`.

## Reviewed Windows visual correction

Actual Windows acceptance of EXE `c2cf77a740c3a96ffb06238da6364490313d78e416f40f072111eeee1b3ce67e`
found an application-owned white non-client scrollbar in the dark interface.
The focused `src/ui.cpp` correction removes that top-level native bar and draws
a theme-aware D2D track/thumb inside the existing functional-pane padding.
Source SHA-256:
`9eea28ffb045dc57d16f04b0345da5fa535b650b4c00f632783993554bd024b5`.

Root and the independent reviewer completed the delta review with no unresolved
blocker. `SCROLLBAR_ROOT_REVIEW.md` and `SCROLLBAR_PEER_REVIEW.md` cover bounded
geometry, signed DPI-scaled coordinates, capture/reentrancy/lifecycle, resize
clamping, canonical scroll memory and preservation of native editor/WebView
keyboard behavior. The existing header and all protocol/service/shared-core
sources are unchanged. A dedicated UI Automation ScrollPattern is not added;
native child accessibility and focus-driven scrolling remain available.

This delta is **APPROVED FOR ISOLATED PREVIEW REBUILD**. The original shared
gate is retained in `R20_INITIAL_SHARED.json`; the current R20 digest must be
recorded before invoking any compiler. Corrected-binary Windows visual/input
checks remain a subsequent execution gate. Previous native test receipts may
be reused only for executables proven byte-identical in the new build. The
firmware build and its qualification boundary are unchanged.
