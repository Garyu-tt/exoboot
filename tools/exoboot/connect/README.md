# Exoboot Connect — native presentation R02

Connect is a separate Windows x64 C++20/Win32/Direct2D application that observes an **existing** local Exoboot gateway. It contains no Python, Node.js, Electron, Qt, USB control client or firmware updater. This source increment makes the Connect window, tray, settings, discovery and honest connection states executable; it does not claim the complete plug-and-play/pairing acceptance of [issue #269](https://github.com/Garyu-tt/exoboot/issues/269).

## What is implemented

- Four native, keyboard-accessible pages: Status, Devices, Notifications, Settings. The tray has five actions. Clicking its icon while the normal window is hidden opens the same live status panel as a work-area-clamped flyout; leaving it hides the panel and cancels a pending Open. Explicit Open Connect restores the normal bounds/page. Custom caption buttons, resize, minimize/maximize/restore and a per-user Windows-session singleton are implemented.
- The body remains accessible on a short work area: caption/navigation/footer stay fixed, measured text and narrow action groups reflow, and the themed body scrollbar supports wheel, drag, paging and deferred Tab-focus reveal. Initial, minimum and DPI-change bounds fit the monitor work area; no standard full-window scrollbar is added.
- Guest, notifications and startup retain native checkbox behavior with a shared-palette toggle presentation. Theme/language retain native ComboBox selection and keyboard behavior; their closed fields and popup rows use the same flat palette and canonical vector chevron. High contrast uses system colors and native button/checkbox fallback. Native accessibility providers and actual dropdown painting require Windows qualification.
- Read-only present-device metadata through SetupAPI and `RegisterDeviceNotificationW`, restricted to the documented MEAPI interface GUID. No device interface is opened or claimed. Arrival/removal merely requests another bounded observation.
- One background observer reads `GET /api/v1/status` from a configured existing gateway. No gateway process is spawned, no Python interpreter is launched, no driver is installed and no credentials are read or copied.
- Strict exact authority `http://127.0.0.1:PORT/`, including the numeric port in Host. No DNS names, HTTPS endpoint invention, username/password, paths, query, fragments, alternate numeric host forms, proxies, cookies, automatic authentication or redirects. The upstream server currently binds this numeric IPv4 loopback authority only.
- Bounded HTTP/JSON validation of the actual `api_version`, `source`, `connected`, `epoch`, frame metadata and capabilities. Each status body is at most 16 KiB; malformed/duplicate JSON members, invalid UTF-8, out-of-range numbers, excessive nesting and contradictory frame state are rejected.
- Ready requires a fresh, valid real (`headless-session`/`desktop-session`) online gateway with a nonzero epoch and status/snapshot capabilities. In the existing worker, `connected` is published after successful signed INFO. Connect relies on that existing gateway contract; it does not claim independent cryptographic verification of the device through HTTP.
- Explicit **Open Exoboot** rechecks the same authority/configuration/epoch in a request started after the click. A pending pre-click response cannot complete this action. Reconnect, Guest, pause, URL changes, stale observations and synthetic sources cancel or prohibit opening.
- A native Windows `Shell_NotifyIconW` notification fallback and state tooltip, with one notice per qualifying transition/epoch. Clicking a notification restores Connect and refreshes status; it never directly opens a controlling surface, because `NIF_INFO` click callbacks have no per-notification epoch identity. The separate Open button performs fresh verification. Guest and offline mode do not emit device-ready notices. Notification opt-out is available.
- Per-user atomic local preferences; explicit startup toggle controls only Connect's own HKCU Run value. Guest and offline mode cannot change startup. Guest can read gateway status but cannot open its potentially controlling Web surface.
- RU/EN text and shared Obsidian/Daylight/Windows-following theme. The real shared `vector_d2d.hpp` renderer draws canonical SVG-derived geometry. The new transparent Connect mark preserves both original Exoboot chevron paths and adds a small link detail. The logo is not placed on an icon tile.
- `--offline` is a toolchain-free UI-validation mode: no PnP enumeration, device notifications, HTTP, browser launch, system-tray registration, normal preference read/write or autostart modification. It has a separate singleton/window class, remains visible even with `--background`, and closing this offline window exits the process.

The normal Close button hides Connect into its tray. Tray **Exit** closes only Connect, not the gateway. Starting Connect again restores the existing window; it does not start another observer. `--background` starts hidden only when the tray was successfully added. The history contains up to 100 in-process state transitions; it is not a shared persistent notification service.

## Existing backend boundary

The source base is Exoboot `46b741f4f51efd6525c22e1aa53caa2538a34815`; the status contract comes from `tools/exoboot/meapi_http.py::GatewayView._status_locked` and the successful-authorized-INFO transition from `meapi_kvm.py::capture_loop`. The code uses no new routes or command IDs. The earlier shared-interface `/api/interface` extension is not required by Connect.

The existing headless gateway is `tools/exoboot/meapi_gateway.py`. Its packaging/runtime is an external dependency, visibly reported when unavailable; this native EXE does not make the Python gateway a hidden application runtime or silently install it. Initial on-console pairing, trusted-PC lists, one-time tokens and revocation remain missing firmware/coordinator interfaces. A saved key is not invented or advertised as completed pairing.

HTTP 401/403 and unsupported schema responses remain actionable failures and stop periodic retries until an explicit refresh/configuration/device event. Generic gateway `message` text is displayed as explanatory text, never parsed into a fabricated auth success or pairing result. HTTP refusal is labelled as gateway refusal, not proof that the console rejected a particular key.

## Build, after source review

Do not configure or build before the parent R20 source review and recorded source digest. CMake checks the explicit gate **before** `project()`, so compiler-identification probes do not run prematurely.

Use the already isolated, pinned LLVM-MinGW x64 toolchain on the Linux server. No compiler/SDK belongs on the owner's laptop. For example, with the actual existing toolchain path supplied:

```sh
cmake -S tools/exoboot/connect -B build-connect-windows -G Ninja \
  -DEXO_CONNECT_SOURCE_REVIEWED=ON \
  -DCMAKE_TOOLCHAIN_FILE="$PWD/tools/exoboot/connect/cmake/mingw-x64.cmake" \
  -DEXO_CONNECT_TOOLCHAIN_BIN=/absolute/path/to/existing/llvm-mingw/bin \
  -DCMAKE_BUILD_TYPE=Release
cmake --build build-connect-windows
```

Outputs: `ExobootConnect.exe` and offline `ExobootConnectTests.exe`. No WebView2 SDK is needed. Application links only Windows system APIs and statically linked C++ support. Preserve the actual toolchain runtime license notices alongside any portable release. Linker timestamps are disabled for reproducibility; final release hashes and repeated-build comparison must come from actual build evidence.

`scripts/generate_icon.py` is **Linux build-time tooling only**. It reads `assets/connect.svg`, preserves the exact chevrons, rasterizes each target directly with 8× antialiasing and writes transparent PNG-backed ICO entries at 16/20/24/32/40/48/64/128/256. `--check` checks the derivative bytes and provenance. At runtime, small/large window and tray icons are rendered directly from the same shared vector geometry at the actual DPI; small masks are not upscaled.

## Meaningful tests and qualification

`tests/core_tests.cpp` covers authority escapes, duplicate/invalid/contradictory status bodies, truncated responses, synthetic versus real source, current session/epoch, Guest/offline/pause, expiration, notification dedup and the pre-click-in-flight-response race. It is a terminating executable with no Windows discovery, network or USB code linked.

After the source gate and build, run the suite and a bounded `ExobootConnect.exe --offline` UI pass: RU/EN, light/dark, 100/125/150% DPI, caption pointer and keyboard activation, resize, Tab navigation, singleton restore, settings without normal-profile writes, native accessibility names and cleanup. Offline intentionally creates no tray, so flyout/notification/tray behavior is not covered by this pass. A separately authorized controlled loopback fixture may then qualify HTTP/shell edge behavior; that is not a physical Switch test. Native notification display/click behavior and Windows shell masking need actual Windows evidence. Record unexecuted checks explicitly. See [LIMITATIONS.md](LIMITATIONS.md).

## Primary Windows API references

- [Registering device notifications](https://learn.microsoft.com/en-us/windows/win32/devio/registering-for-device-notification)
- [RegisterDeviceNotificationW](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-registerdevicenotificationw)
- [WinHTTP option flags](https://learn.microsoft.com/en-us/windows/win32/winhttp/option-flags)
- [Notification area guidance](https://learn.microsoft.com/en-us/windows/win32/shell/notification-area)
- [NOTIFYICONDATAW](https://learn.microsoft.com/en-us/windows/win32/api/shellapi/ns-shellapi-notifyicondataw)

The initial reviewed revision was cross-compiled on mirbi-linux; its exact
inputs and logs are retained under `review/server-build/attempt01`. The later
checkbox/combo presentation correction requires a fresh digest/review/build
and Windows acceptance. See the current R20 record and build result rather
than treating the older executable as proof for newer source. No physical
console action was performed in this lane.
