# Independent UI and desktop integration source review

Date: 2026-12-17. Reviewer: desktop-services implementation agent, independent
of the native UI author. This review is part of the R20 gate.

## Scope and evidence level

Reviewed `src/ui.cpp` in full, with `include/companion/ui.hpp`,
`include/companion/ui_model.hpp`, and the desktop service contracts. The review
examined ownership, Win32 message handling, capability gates, layout and DPI,
native controls, drawing, settings actions, dialogs, tray behavior, and the
embedded WebView callback boundary.

No compilation, executable launch, Windows UI inspection, physical console
operation, or firmware update was performed by this reviewer. A source review
does not establish R21, R22, or R23 acceptance.

## Findings and disposition

| ID | Finding | Required correction / disposition |
| --- | --- | --- |
| UI-01 | `run()` could return on `GetMessageW` failure while its HWND was still live. The original destructor only released rendering resources; the window's user data and child subclass data could outlive `UiHost`. | **Corrected and reread.** The error path closes WebView and destroys the HWND, the destructor provides a fallback before releasing resources, and `WM_NCDESTROY` clears `window_` after the final default-window call. |
| UI-02 | Any notification change rebuilt all three list views. Unrelated activity therefore cleared the selection and scroll position of files/modules. | **Corrected and reread.** Each list updates only when its own data or locale changes. File/module selection is restored by stable path/ID, notification selection by record. Redraw and the synchronization guard are restored by RAII even on exceptions. |
| UI-03 | The button subclass performed allocating C++ work without an exception barrier, although the main window procedure already had one. | **Corrected and reread.** The subclass removes itself on destruction and catches C++ exceptions around its event handlers, preventing propagation across the Win32 callback ABI. |

No invented device readings, enabled unsupported firmware operation, or
automatic flashing path was found in the UI source. The final service layer
remains responsible for rechecking capabilities independently of button state.

**Source-readiness verdict:** all findings from this independent review are
closed in the reviewed source. No remaining source-level blocker was identified
for advancing these UI/desktop components to the R21 build gate. This is not a
claim that the build or Windows acceptance already succeeded.

Reviewed source fingerprints after corrections:

| File | SHA-256 |
| --- | --- |
| `src/ui.cpp` | `88801b929869229c83b9bab08cf9961089d9efa09383b5928b2a895cbf462a82` |
| `src/platform.cpp` | `4eb441cf57b99d9e8f357b85d6102c3015ef509352b3c22ab8dc79acb450e3d9` |
| `src/webview.cpp` | `cf75c8eb8fd0f7b2291a9a406b73ab86a61fd8f866dab9bb06766c015cd2b435` |

## Reviewed behavior

- The dashboard obtains values from `UiState` optionals and shows an absent
  reading rather than a fabricated number. Graphs draw finite received samples
  and show a waiting state when fewer than two samples exist.
- Wi-Fi, boot profiles, files, modules, and update installation depend on
  explicit capability flags. The UI describes missing contracts. Package
  validation and physical installation are distinct actions.
- An update install action requires both the capability and a validated archive,
  followed by an operator confirmation. The current firmware gate must remain
  false until autonomous console rollback is actually supported and accepted.
- Key import selects an existing binary file through a native dialog. It is
  described as local storage of an existing administrator key, not creation of
  console trust. Removing a saved key explains its local-only effect.
- Autostart is dispatched only by the checkbox action. Snapshot synchronization
  sets check state under a synchronization guard and does not dispatch a toggle.
- The WebView layout callback uses physical client pixels. Resize and page
  switches update visibility/bounds; only Open IPMI initiates navigation. Normal
  window teardown invokes the null-parent close callback before destruction.
- Direct2D target loss discards target resources so they can be recreated.
  Per-monitor DPI changes update D2D DPI, native fonts, window bounds, and control
  layout. Child controls are clipped out of the scrolling content viewport.
- Native button/edit/combo/list controls provide keyboard handling. Navigation
  supports arrows, F6, and Ctrl+number shortcuts. Input controls receive localized
  accessible names through `IAccPropServices` when available.
- Themes include light, dark, Windows-following, and a Windows high-contrast
  palette. Reduced-motion preference disables continuous interface animation.
- Closing to tray requires the setting and a successfully added tray icon.
  Explorer restart recreates the icon. Explicit Exit destroys the window.
- Native Open/Save cancellation is distinct from an error. The selected Unicode
  filename is passed as structured action data rather than as a shell command.

## Desktop service review corrections

Self-review and the root review produced these completed corrections:

- Settings and DPAPI file replacement retain recovery files if `ReplaceFileW`
  fails after moving an existing file. There is no blind retry or
  delete-then-write fallback over an uncertain replacement state.
- Loader extraction publishes a flushed sibling temporary file; an interrupted
  extraction cannot leave a partial DLL at the final digest-named path. Existing
  bytes are verified and held without write/delete sharing for the DLL lifetime.
- The SHA-256 hash-object size is accepted only when the returned byte count is
  exactly `sizeof(length)`, the size is positive, and it is at most 1 MiB.
- A missing local administrator-key blob returns false without an error so the
  first run does not warn about a credential the operator has not imported.
  Corrupt, inaccessible, or undecryptable blobs still report an error.
- Navigation is cancelled before URI parsing, then allowed only for the
  configured loopback origin. Errors in parsing keep the cancellation in place.
- Null COM output pointers on otherwise successful calls are converted to an
  explicit error, avoiding a permanently pending IPMI status.
- The upstream web console's existing `window.confirm` remains enabled; native
  host objects, web messages, popups, external schemes, browser permissions,
  and downloads are denied.
- The configured default is `http://127.0.0.1:8765/`, matching the pinned upstream
  gateway. It is not presented as a firmware-resident Wi-Fi endpoint.

## WebView2 IID verification

The actual Microsoft.Web.WebView2 1.0.3179.45 header on the isolated server was
read and matched against every WebView2 IID referenced by `src/webview.cpp`.
All 13 have initialized definitions of the form
`EXTERN_C __declspec(selectany) const IID ... = {...};` in that header:

1. `IID_ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler`
2. `IID_ICoreWebView2CreateCoreWebView2ControllerCompletedHandler`
3. `IID_ICoreWebView2NavigationStartingEventHandler`
4. `IID_ICoreWebView2NavigationCompletedEventHandler`
5. `IID_ICoreWebView2NavigationCompletedEventArgs2`
6. `IID_ICoreWebView2NewWindowRequestedEventHandler`
7. `IID_ICoreWebView2PermissionRequestedEventHandler`
8. `IID_ICoreWebView2DownloadStartingEventHandler`
9. `IID_ICoreWebView2LaunchingExternalUriSchemeEventHandler`
10. `IID_ICoreWebView2WebResourceRequestedEventHandler`
11. `IID_ICoreWebView2ProcessFailedEventHandler`
12. `IID_ICoreWebView2_4`
13. `IID_ICoreWebView2_22`

`IID_IUnknown` comes from the Windows `uuid` link dependency. A handwritten or
generated WebView2 GUID translation unit is unnecessary for this pinned SDK and
could introduce duplicate definitions. No GUID value was guessed. The complete
dependency digests and primary Microsoft references are in `docs/WEBVIEW2.md`.

## Gates remaining after source review

R21 must still establish successful cross-compilation and linkage with the
actual pinned MinGW toolchain and embedded loader resource. R22 must establish
actual rendering, keyboard operation, DPI, accessibility, close-to-tray behavior,
settings persistence, and WebView lifetime behavior on Windows. R23 requires
explicitly authorized physical-console checks; this review provides no evidence
of an attached console or a successful hardware operation.

## R21 attempt 02 targeted compiler corrections

Date: 2026-12-17. Implementer and source-diff reviewer: `native_ui` agent.
This addendum records a targeted correction after the independent R20 review;
it does not replace the independent findings or claim a successful rebuild.

The actual MinGW build reported four template deduction errors where the
initial-window calculation mixed Win32 `LONG` rectangle fields with `int`
arguments to `std::min` and `std::max`. Work-area dimensions and coordinates
now cross that boundary with explicit `static_cast<int>` conversions before
the calculations. Both types are signed 32-bit in the Windows x64 ABI; the
centering and maximum-window-size formulas are otherwise preserved.

The four reported aggregate-initializer warnings were corrected by zero
initializing `HIGHCONTRASTW`, both `SCROLLINFO` objects, and `MONITORINFO`, then
assigning their `cbSize` fields explicitly. Remaining fields retain their
previous zero defaults or explicit assignments.

The source diff was read back and is limited to these reported errors and
warnings. No compiler, CMake configuration or runtime test was run by this
implementer. Root must review the new source digest before the next build.

Post-correction `src/ui.cpp` SHA-256:
`3a8551d7c5720c8ace119db46bd2bcbb206822b88341ddefbb73e681ff0a71d5`.

## R22 findings and Exoboot navigation/design revision

Date: 2026-12-17. Implementer and source self-review: `native_ui` agent. The
independent desktop-services reviewer is reviewing this revision separately.
The changes below require a fresh reviewed source digest and Windows rebuild.

### Observed runtime findings and targeted corrections

The Windows acceptance agent reported an empty top-level window title/UIA Name
and navigation controls reported as UIA Panes without an Invoke pattern. Those
were actual observations from the earlier executable; this addendum does not
claim the corrected executable has already passed a repeat check.

- `WM_NCCREATE` now stores the host pointer and then delegates to
  `DefWindowProcW`, preserving standard native initialization. The previous
  direct `TRUE` return bypassed that default processing.
- Navigation and action controls now retain `BS_PUSHBUTTON` and their native
  Button semantics. Their appearance is rendered through the documented
  `NM_CUSTOMDRAW` prepaint callback; the manifest already requests common
  controls version 6. Pressed, disabled and focus states are passed to the
  existing painter. No synthetic UIA role or fake Invoke provider is installed.
- `WM_COMMAND` accepts notifications only from the matching, visible, enabled
  child HWND. The existing `BN_CLICKED` requirement remains. Selection, focus
  and paint notifications do not dispatch a USB connection action.

Primary Microsoft references: [Managing Application State](https://learn.microsoft.com/en-us/windows/win32/learnwin32/managing-application-state-)
and [NM_CUSTOMDRAW for buttons](https://learn.microsoft.com/en-us/windows/win32/controls/nm-customdraw-button).

The baseline's unexpected USB connection was investigated separately by root
and the Windows acceptance agent. Source inspection found only one UI
`ConnectDevice` dispatch, behind the USB connect button's `BN_CLICKED` path;
initial combo selection, navigation, focus changes and snapshot synchronization
do not request connection. The new sender/visibility checks are an additional
boundary, not proof of the original event's cause.

### Navigation contract

The pinned upstream [sidebar route registry](https://github.com/Garyu-tt/exoboot/blob/fbf9cde4ddf26039fd1df3af3aa38d9f5fca9781/nyx/nyx_gui/frontend/registry/sidebar_routes.inc)
uses SYSTEM, PLATFORM and ADMINISTRATION headings. Companion reuses those
headings and adds one folder for desktop preferences/history:

| Root folder | Leaf pages | Visible controls inside the folder |
| --- | --- | --- |
| System / Система | Dashboard, Boot, Files | Back + 3 |
| Platform / Платформа | Connections, MEAPI, IPMI | Back + 3 |
| Administration / Управление | Updates, Pairing, Diagnostics, Modules | Back + 4 |
| Companion | Notifications, Settings | Back + 2 |

The root shows four folder controls. A folder shows its children and Back,
with no more than five controls. The twelve original `UiPage` endpoints are
unchanged. A compile-time invariant checks exact leaf coverage, duplicates and
the five-control bound. Opening a different folder shows its first page;
returning to the root retains the current page.

Arrow keys move focus among the current visible navigation controls. Enter or
Space uses native button activation. Ctrl+1 through Ctrl+4 opens folders,
Alt+Left returns to the root, Ctrl+comma opens Settings, and F6 moves between
navigation and content. Layout does not hide and reshow an already visible
navigation control during ordinary snapshot updates, preserving focus.

### Source assets and palette

The hand-drawn D2D/GDI icon switches and independently drawn brand mark were
removed. The UI consumes `companion::assets::GetIcon` from the verified asset
pipeline. It uses upstream BMP coverage for Overview/Boot, original symbol
coverage for other pages/folders/Back, and the original Exoboot logo geometry
for Brand. Semantic page assignments are Companion's documented adaptation;
the firmware's own sidebar is text-only.

Both renderers preserve source aspect ratio and tint actual alpha coverage.
Direct2D caches premultiplied BGRA bitmaps. GDI caches top-down 32-bit DIBs and
uses `AlphaBlend`; the build must link `msimg32`. Theme changes and render-target
loss release the relevant cached resources. The native window/tray icon is
derived from the same upstream Brand mask. Missing or malformed mask data is
not replaced with a fabricated glyph.

The dark palette reads the exact tokens in the vendored
`resources/upstream/bdk/exo_ui_theme.h`. Surface geometry follows its zero
corner radius and no longer uses the previous pastel panel shadows. Light
mode is explicitly labeled as a Companion desktop adaptation. The local
Obsidian preset is not evidence of a connected console's current theme.

### Theme synchronization boundary

`UiConsolePalette` is a typed integration model with fourteen 24-bit RGB roles,
dark/light metadata, a name, revision and host session epoch. It does not add a
firmware opcode or assume an undocumented response layout.

A received console palette is applied only when all of these conditions hold:

1. The user has enabled console-theme synchronization.
2. The service reports `Synced` and a connected console.
3. A palette snapshot exists, its session epoch matches the current nonzero
   host session epoch, and every RGB role is within the 24-bit range.
4. The application is outside offline acceptance mode and Windows high
   contrast is not overriding application colors.

The checkbox persists the user's intent. A separate status reports
Disconnected, Unsupported, Pending, Synced or Error. Current firmware lacks a
supported theme GET contract; the service must therefore publish Unsupported
while connected and leave the palette empty. The top-level theme indicator
cannot become synchronized merely because USB HELLO succeeded. A disconnected
or stale snapshot cannot retain the previous device's applied colors.

Manual Obsidian/light/Windows preferences remain the local fallback. Windows
high-contrast colors retain precedence and the UI explicitly explains that
override.

### Offline acceptance and evidence limits

`UiState::offline_mode` disables USB discovery/selection/connect/disconnect,
Wi-Fi controls, device-query buttons and F5 device refresh in the UI. Root's
service-level offline implementation remains the authoritative transport gate;
UI disabling alone is not a hardware-isolation claim.

The source changes were read back and `git diff --check` completed without
reported whitespace errors. No compilation or Windows execution was performed
by this implementer. Repeat Windows checks must verify title/UIA Name, native
Button/Invoke behavior, folder counts, keyboard focus, actual icon rendering,
theme status, scrolling settings, offline isolation and resource lifetime.

Pre-independent-review fingerprints for this revision:

| File | SHA-256 |
| --- | --- |
| `src/ui.cpp` | `bfe4b4f7ab43f688245871c80f8f4619d2aa338a9efae2886d88e7eb32b19ca6` |
| `include/companion/ui_model.hpp` | `8bce9e91f62c1446c9a59358ceb1ed6221a12e97143f85d948d44036799fa7ee` |
