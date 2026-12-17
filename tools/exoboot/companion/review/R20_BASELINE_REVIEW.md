# R20 source review and build decision

> Historical baseline decision below. The 0.2.0 shared-interface delta is still
> undergoing aggregate review; the old R20.json intentionally rejects its source
> digest. See ROOT_SHARED_INTEGRATION_REVIEW.md and the linked peer reports.
> Do not compile the changed application until a fresh completed R20 is recorded.

Date: 2026-12-17, Europe/Kyiv user context.

## Decision

The complete native Companion source is approved for an isolated **preview**
Windows x64 build after the four linked source reviews. This decision closes
the pre-compilation review gate for implemented application paths. It does not
qualify a final firmware release, unavailable hardware APIs, or the unseen R00
archive. No application compilation preceded these implementation and review
passes. The exact approved content is recorded in `R20.json`.

## Independent ownership and reviews

| Implementation | Independent reviewer | Evidence |
|---|---|---|
| Root integration, package parser, main, CMake/build scripts | firmware_contracts | [ROOT_SOURCE_REVIEW.md](ROOT_SOURCE_REVIEW.md) |
| DeviceClient and protocol codec | native_ui | [DEVICE_SOURCE_REVIEW.md](DEVICE_SOURCE_REVIEW.md) |
| Win32/D2D/DWrite UI | desktop_services | [UI_SOURCE_REVIEW.md](UI_SOURCE_REVIEW.md) |
| Settings, DPAPI, diagnostics, WebView | root | [PLATFORM_SOURCE_REVIEW.md](PLATFORM_SOURCE_REVIEW.md) |

Each implementation was reviewed by an agent other than its primary author.
Concrete lifecycle, stale-observation, credential-lifetime, journal-concurrency,
SDK-path and control-selection defects were corrected and read back before
approval. No unresolved P1/P2 finding remains in the reviewed application scope.
The small final telemetry label explicitly describes the measured PING+STATUS
pair. Resource embedding, manifest, loader digest and library inputs are covered
by the build digest alongside all implementation and test sources.

## Firmware boundary

Contracts are pinned to Exoboot `fbf9cde4ddf26039fd1df3af3aa38d9f5fca9781`.
The C++ client implements existing wire behavior, not invented firmware commands.
The normal app exposes read-only MEAPI operations. A/B archive validation is real
but neither proves publisher authenticity nor hardware compatibility. Staging,
activation, update installation, reboot, enrollment and power commands are not
exposed by the Companion device API. Embedded IPMI retains the upstream owner's
explicit web-console confirmations; opening the page does not activate them.

The required standalone 60-second rollback is absent from the qualified firmware
contract. This blocks installation at the service and API levels, regardless of
UI state. Wi-Fi management, new pairing/tokens, general boot selection, SD files,
modules and missing telemetry remain documented firmware dependencies. Honest
disabled integration states are not counted as completed firmware features.

## Next gates

R21 must compile and link using the pinned project-local MinGW-w64 toolchain on
mirbi-linux. Offline tests must execute and their actual output be retained.
R22 must run the built PE on Windows and record observed UI/runtime behavior.
R23 remains separate physical-device qualification without automatic flashing.
R24 can package a clearly labeled preview; a final release requires the remaining
firmware contracts, R00 reconciliation and hardware acceptance.

Any later source change invalidates the digest. Review the concrete change,
record its disposition below, and refresh the digest before rebuilding. Do not
disable or bypass the guard to resolve a compiler error.

## Post-review changes

### Build attempt 01

The first post-review compile found a missing closing brace after the `Hex`
helper in `package.cpp` and a missing explicit `<objbase.h>` include in `main.cpp`
when `WIN32_LEAN_AND_MEAN` is set. Root reviewed and corrected the exact syntax
and include scope. Neither correction changes the firmware contract or operation
boundary. The source digest is refreshed before the next compiler invocation.

The initial source checkpoint also normalizes one extra EOF blank line in the
UI source. Vendored zlib files and the upstream license remain byte-for-byte
unmodified, including their original trailing whitespace.

### Build attempt 02

The UI author corrected four `int` versus Win32 `LONG` template deductions by
using explicitly converted 32-bit pixel dimensions; root reread the diff and
confirmed the geometry formulas are unchanged. Four Win32 structures now use
zero initialization followed by their explicit `cbSize`. The detailed source
review is appended to `UI_SOURCE_REVIEW.md`.

The official WebView2 SDK imports `EventToken.h`, whereas MinGW distributes
`eventtoken.h`. Root read the actual generated MinGW header and added a
case-only forwarding include under `cmake/mingw-compat`, enabled only for a
MinGW target on a Unix host. No SDK bytes, COM layout or GUID were rewritten.
CMake now checks the exact header digest and treats the official SDK as a
system include. This change was reviewed before the next build.

Release packaging now includes original Microsoft, LLVM and MinGW license
notices for embedded/static components. The build script copies those notices
and the project/puff licenses into `dist/licenses`; it adds no runtime dependency
and does not affect the firmware operation boundary.

### Build attempt 03

All UI, device and platform translation units compiled. The WebView loader's
size guard used a `MAXULONG` macro absent from the selected lean SDK headers.
Root replaced it with `std::numeric_limits<ULONG>::max()` and its explicit
standard header. The unsigned 32-bit API bound is unchanged; the corrected
conversion is reviewed before refreshing the source digest.

### Windows observations and owner-directed Exoboot visual revision

The successful baseline build and Windows run produced concrete title/button
accessibility findings. The owner then required actual Exoboot icons and palette,
no more than five navigation entries at every level, and a console-theme sync
path. The source delta replaces the initial artwork, adds four root folders,
preserves native control accessibility, and introduces session-bound theme state.
The current firmware has no theme GET (F09); no new opcode or fake Synced state
is introduced. The old unused handmade SVG was removed.

The process-only `--offline` mode blocks native USB discovery/open/reconnect and
saved-key loading/import/removal for UI acceptance. A saved device preference is
preserved. A concrete review finding also corrected invalidation after a persisted
key replacement if the subsequent reload fails.

Independent review evidence for this delta:

- [UPSTREAM_VISUAL_REVIEW.md](UPSTREAM_VISUAL_REVIEW.md): native UI, exact icon
  rendering, hierarchy, accessibility and palette/session application.
- [SERVICE_DELTA_REVIEW.md](SERVICE_DELTA_REVIEW.md): CLI/service/settings,
  offline guards, current firmware theme boundary and credential invalidation.
- [ROOT_DELTA_REVIEW.md](ROOT_DELTA_REVIEW.md): independent extraction/ICO
  generator review and peer reread of the service/UI corrections.
- [UI_SOURCE_REVIEW.md](UI_SOURCE_REVIEW.md): implementation addenda and actual
  Windows findings, without claiming a new runtime result before the retest.

The exact reviewed source replaces the baseline digest before build attempt 05.
The old binary's successful rebuild is retained as historical evidence and does
not qualify the updated executable; the latter needs its own build and R22 result.

### Separate offline profile and requested Guest mode

Windows preflight found a newly running old preview instance that this task had
not launched. It was left untouched. The CLI now accepts a named QA profile only
with `--offline`, selects a validated sibling LocalAppData directory, and freezes
that process choice before services start. The normal profile remains separate.
Windows startup changes are blocked in offline mode at both UI and service levels.
[OFFLINE_PROFILE_REVIEW.md](OFFLINE_PROFILE_REVIEW.md) records the independent
review; root also read the complete platform mutex/path and native-control delta.

The owner's additional Guest mode checkbox is implemented on Connections. It
uses only the existing public USB observations, skips owner-key loading, rejects
key/autostart changes, does not remember the guest-selected device and suppresses
automatic reconnect. A mode transition closes WebView on its owning thread,
signals USB cancellation, and retires authorization and session observations on
the serial worker. IPMI cannot reopen while a transition or guest restriction is
active. The connection-selection commit shares the admission mutex with mode
intent. Malformed saved settings start in guest mode before credential access.

The independent [GUEST_MODE_REVIEW.md](GUEST_MODE_REVIEW.md) and
[GUEST_UI_REVIEW.md](GUEST_UI_REVIEW.md) approve these concrete service/UI changes.
The platform author documented the three persistence lines in
[GUEST_SETTINGS_REVIEW.md](GUEST_SETTINGS_REVIEW.md); root and the service reviewer
read them independently. The latest UI wording describes public state without
unnecessary protocol jargon and accurately says that changing autostart is
unavailable, rather than claiming to remove an existing Run entry.

The sources are approved for build attempt 06 after renewing the complete digest.
This approval does not claim a Windows guest-checkbox result, physical guest
session qualification, live theme synchronization or autonomous rollback. The
previous source review's runtime boundaries remain in force.

### R22 evidence clarification: UIA client registration

The later Windows investigation identified a failure in the PowerShell test
client's automatic standard-proxy registration. Explicit registration of 40
providers on a second call in the same client process exposed Button, keyboard
focus and Invoke on the unchanged build 06. No application change or rebuild was
needed for that observation. The earlier Pane-only output was confounded by the
test client and does not prove a defect in the former button implementation.
The current standard-push-button/custom-draw implementation is retained and
runtime-verified. The actual window-caption correction is independently verified.
Details and primary Microsoft sources: [UIA_HARNESS_FINDING.md](UIA_HARNESS_FINDING.md).
