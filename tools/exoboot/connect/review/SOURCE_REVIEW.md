# Connect R02 source self-review

Historical note: the original self-review below preceded attempt01. That
reviewed revision subsequently built successfully on mirbi-linux. The current
semantic-control painting delta is separately described in
`CONTROL_PAINT_SOURCE_REVIEW.md`; its fresh review/digest/build supersedes the
older executable for UI acceptance. No device operation is implied by either
source or build evidence.

Status: complete for independent review. This is source review, not compiler,
Windows-runtime or physical-device acceptance. No application/test compilation,
CMake compiler-identification probe, executable test, USB operation or firmware
action has been performed in this lane.

## Actual contract and ownership

The implementation reads the existing `tools/exoboot/meapi_http.py`
`GatewayView._status_locked` API v1 and relies on the existing signed INFO then
`connected` transition in `tools/exoboot/meapi_kvm.py::capture_loop`. It adds no
backend routes, wire commands, login/pairing operations or credentials. Windows
discovery uses only SetupAPI present-interface metadata and documented-class
device notifications. Source contains no device-handle open, WinUSB, USB claim,
reset or firmware-control call. `CreateFileW` is limited to Connect preferences.

`core.cpp` separates metadata presence, answering gateway, synthetic source,
current real session, denied/unsupported response and Guest mode. Ready is not
derived from USB discovery or free-form message text. It requires current
configuration, real source, online session, nonzero epoch and status/snapshot
capabilities. HTTP is not represented as a fresh cryptographic device attestation.

## Trust, lifetime and resource checks

- URL parsing admits only canonical numeric IPv4 loopback with a nonzero explicit
  port and no path/userinfo/query/fragment. WinHTTP uses no proxy, redirect,
  cookies or automatic authentication. Host/Origin preserve the exact authority.
- HTTP response/body, JSON recursion, item/string/key sizes, Unicode and integers
  are bounded. Duplicate keys and contradictory current-frame fields fail closed.
- Open is a separate user action. The observer request ticket must originate
  after that click, and authority/configuration/epoch/freshness are revalidated.
  An in-flight pre-click response cannot complete it. Guest, pause, URL change,
  window close and session change cancel or prohibit the pending action.
- One worker owns observation only. It publishes a latest-value result through a
  mutex and posts no heap pointer. Configuration changes discard obsolete replies;
  shutdown nulls the destination HWND, stops and joins the bounded request worker.
- The singleton is scoped to current user and Windows logon session. Offline QA
  has a separate mutex and window class, and never reads/writes normal Connect
  preferences, registers a tray icon, discovers PnP devices, sends HTTP or opens a browser.
- Preferences are typed and bounded, written through an owned CREATE_NEW temp
  file, flushed and atomically renamed. Reparse/ordinary-file checks are present.
  A temp-file name collision does not delete a file this call did not create.
  Autostart has one explicit UI toggle for Connect's own quoted HKCU Run value.
- D2D factory/painter/targets, native fonts/brushes/icons, notification registration,
  tray ownership and COM lifetimes have paired cleanup. Icon allocation precedes
  GDI handle creation; each icon is rendered at destination size with premultiplied
  alpha. Shared geometry survives only device-independent target recreation.
- Caption buttons remain native BUTTON controls with accessibility names.
  Custom-draw dispatch is restricted to known push buttons. Layout hides only
  controls leaving the current page; periodic observations preserve the focus
  and caret of existing visible controls, including when the parent is hidden.
  Escape follows normal Close handling and exits the isolated offline process.
- The tray flyout reuses this same live panel and observer, captures normal
  bounds/page before temporary placement, clamps to the tray monitor work area,
  repositions after synchronous DPI changes and cancels pending Open on external
  activation. Its own modal help retains activation ownership. Explicit normal
  restore/minimize/maximize leaves flyout mode; the Settings tray action applies
  its page after normal restoration. Offline does not create this shell surface.

## Corrections made during self-review

Before this freeze, removed three concrete lifecycle/interaction defects:
periodic layout temporarily hid focused controls; Escape could hide an offline
process instead of exiting; closing to tray could leave a pending browser-open
intent. Also narrowed native custom-draw dispatch and avoided a GDI allocation
leak on icon-buffer allocation failure. These are source-inspected corrections;
their physical pointer/keyboard/Windows behavior still requires runtime evidence.

Independent UI review then found a concrete short-work-area defect: fixed-height
content could overlap its actions at high DPI. The scoped correction keeps
caption/navigation/footer fixed and places existing native body controls in a
clipped, vertically scrollable viewport. Text height is measured with the actual
font; narrow action groups and theme/language fields reflow into one column.
Window creation, minimum tracking, DPI changes and flyout placement respect the
current monitor work area. A themed scrollbar supports wheel, paging, drag and
capture cancellation; native Tab focus posts a deferred reveal rather than
dispatching an action. Combo popup height is excluded from scroll extent and
focus bounds. Normal keyboard editing/list scrolling keeps its native behavior.
This changes presentation only; observation, authorization, URL and profile code
are unchanged. Source review is not a claim of executed high-DPI acceptance.

## Notification boundary

The actual current implementation is Windows `Shell_NotifyIconW` / `NIF_INFO`,
not simulated app artwork. An old balloon click supplies tray identity, not the
session epoch. Therefore the click restores Connect and requests fresh status;
only the separate Open button can open Web after the checks above.

Actionable WinRT Toast was evaluated against Microsoft's desktop documentation.
That documented path needs a stable desktop AUMID/installed Start Menu identity
and, for durable out-of-process action activation, a COM activator/registration.
Those installed identity and activation surfaces are not silently created by a
portable observer or offline QA run. The present fallback is explicitly named in
Settings, README and LIMITATIONS; separate Toast action buttons are not claimed.

Primary references:

- <https://learn.microsoft.com/en-us/windows/win32/shell/enable-desktop-toast-with-appusermodelid>
- <https://learn.microsoft.com/en-us/windows/win32/shell/quickstart-sending-desktop-toast>
- <https://learn.microsoft.com/en-us/previous-versions/windows/desktop/win32_tile_badge_notif/respond-to-toast-activations>
- <https://learn.microsoft.com/en-us/windows/win32/api/shellapi/ns-shellapi-notifyicondataw>
- <https://learn.microsoft.com/en-us/windows/win32/winhttp/option-flags>

## Evidence and remaining gates

Root's build-recipe review added `EXO_CONNECT_TOOLCHAIN_BIN` to
`CMAKE_TRY_COMPILE_PLATFORM_VARIABLES`. Nested compiler checks therefore receive
the same reviewed isolated server toolchain path instead of losing that cache
input. This changes build configuration only; no compiler probe was run here.

The shared command identifiers now use `EXV_OP_MOVE/LINE/CUBIC/CLOSE`, avoiding
the earlier global `EXV_CLOSE` collision with the semantic Close icon ID. This
lane independently normalized the four identifiers back and recovered the
previous complete-header and painter SHA-256 values exactly. Asset IDs,
coordinates, colors and command numeric values are unchanged. The consumed
header is `afc44f6e335f329d845eb01dbda647ef4b79c54aac4d084642c0d20fd225cfdc`
and painter is `7404f46d8418ea329212b7ff99e0b678e35ec8df7dac24d9c065ee014367bcf9`.

The SVG-to-ICO generator ran and its deterministic `--check` passed. The 256px
derivative was inspected: transparent background, original two chevrons and the
small connection detail, no icon tile. This is artwork validation only.

`tests/core_tests.cpp` is written but unexecuted. It contains meaningful URL
escape, malformed/truncated status, schema/source, stale epoch/configuration,
pre-click request, Guest/offline/pause and notification-dedup cases. Source hash
inventory is `source-freeze.json`; shared renderer/tokens/vectors are included
there as consumed dependencies. An independent review and the parent R20 record
must precede any compilation. Windows/DPI/focus/tray/shell behavior, controlled
HTTP fixture execution, notification delivery and hardware acceptance remain
separate evidence gates. The preferred minimum is 620 by 620 logical pixels,
clamped to a smaller work area with scroll/reflow rather than overlapping body
controls. Actual monitor/DPI combinations still require runtime qualification.
