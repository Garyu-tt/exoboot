# Embedded IPMI and Windows desktop services

This document describes implemented source behavior. Runtime acceptance must be
recorded in `PROGRESS.md`; source review alone is not a Windows execution test.

## IPMI integration boundary

`IpmiWebView` hosts the existing Exoboot web console inside the native Win32
window. The rest of Companion remains C++20, Direct2D and DirectWrite. It does
not launch a browser, Python, Node.js, Electron, or a replacement web gateway.

The firmware reference is `Garyu-tt/exoboot` commit
`fbf9cde4ddf26039fd1df3af3aa38d9f5fca9781`. Its
[`tools/exoboot/meapi_http.py`](https://github.com/Garyu-tt/exoboot/blob/fbf9cde4ddf26039fd1df3af3aa38d9f5fca9781/tools/exoboot/meapi_http.py)
defaults to `127.0.0.1:8765`. That is an existing host gateway, not a production
firmware-resident Wi-Fi/IPMI service. The operator must already have a compatible
gateway running. Companion's default address is `http://127.0.0.1:8765/`.

Opening an IPMI page does not mark the console as connected, validate a gateway's
hardware source, or enable firmware update capability. The browser page reports
its own device state. In particular, a gateway operating in its upstream demo
mode must not be represented as a connected physical console.

## Runtime and reproducible SDK inputs

The build uses Microsoft's `Microsoft.Web.WebView2` SDK **1.0.3179.45**:

| Input | Location / SHA-256 |
| --- | --- |
| Official NuGet package | `https://api.nuget.org/v3-flatcontainer/microsoft.web.webview2/1.0.3179.45/microsoft.web.webview2.1.0.3179.45.nupkg` |
| Package SHA-256 | `70bd381c5d67f97a6a80294001cde125ab5b24b6d36098ad901d8e15efd752d0` |
| Header | `build/native/include/WebView2.h` |
| Header SHA-256 | `cbcdc6a5135b7b09cc82cafac983505aa36fb61c1af12a1020b7605cf1da3829` |
| Loader | `runtimes/win-x64/native/WebView2Loader.dll` |
| Loader SHA-256 | `1970ae5e398666304483203dae64f8bc3327811114ae38bb3484ecbce1386b41` |

The official generated header is included as C interfaces (`CINTERFACE` and
`CONST_VTABLE`). The implementation uses its exact vtables and IIDs, with
reference-counted C callbacks. It does not use guessed interface offsets,
WRL/ATL, an MSVC-specific C++ ABI, or a hand-written substitute SDK.
The pinned header defines all 13 WebView2 IIDs used by this implementation with
`__declspec(selectany)`; a separate generated GUID source file is not needed.
Windows' `IID_IUnknown` is supplied by the ordinary `uuid` link dependency.

The normal release embeds the official x64 loader as **RCDATA 101**. At runtime,
the embedded bytes are checked against the pinned digest and materialized in
`%LOCALAPPDATA%\ExobootCompanion\Runtime`. The file is opened with no write or
delete sharing, checked again, and kept open while the DLL is loaded. Loading
uses an absolute path and only the DLL's directory and Windows System32 for
dependency search. The application never searches the current working directory
or PATH for this DLL. A development build without resource 101 may use only the
same pinned loader from the EXE directory.

This allows **one distributed EXE**, while retaining a small per-user extracted
loader file. Microsoft's **Evergreen WebView2 Runtime** remains a separate
prerequisite; it is not a compiler or SDK. Missing or outdated runtime produces
a visible IPMI error while the rest of Companion stays available. Companion
does not automatically download or install a runtime.

The host requires runtime support for `ICoreWebView2_4` and `ICoreWebView2_22`.
These interfaces are queried explicitly. The latter provides the request-source
filter needed to cover documents and workers; older runtimes are rejected for
the embedded IPMI session rather than silently weakening the integration.

When updating the SDK, update the package lock and the loader digest in
`src/webview.cpp` together, and repeat R20/R21/R22. Merely replacing a DLL will
fail its integrity check.

## UI-thread lifetime contract

The owner must initialize COM as STA and pump a normal Win32 message loop:

1. Construct `IpmiWebView` on the UI thread.
2. `open(parent, bounds, url, callback)` starts asynchronous initialization.
3. `true` from `open` means the attempt was accepted. The callback reports
   `Starting`, `Ready`, `MissingRuntime`, or `Error`.
4. Call `resize` using **physical client pixels**, and `show(false)` when leaving
   the IPMI page. `focus()` moves keyboard focus into the controller.
5. `close()` must run on that same thread **before** the parent HWND is destroyed
   and before `CoUninitialize`.

The layout callback only updates bounds and visibility. A resize or page switch
must not initiate navigation. Only the operator's Open IPMI action does that.

All asynchronous callbacks retain their private state, check cancellation and
parent-window validity, and avoid calling a destroyed UI owner. Closing removes
registered handlers, breaks COM/state reference cycles, closes the controller,
and disables notification callbacks. The loader outlives any pending callback.
Status callbacks should update application state or post a message; they must
not open a nested modal UI or block the STA message pump.

## Address and browser policy

The configured URL must use `http` or `https`, a valid port, and a literal
`127.0.0.1` or `[::1]` host. User-entered `localhost` is canonicalized to
`127.0.0.1` before navigation; it is not resolved through DNS. Credentials in the
authority, encoded hosts, backslashes, spaces, and other host forms are rejected.
Paths and query strings are supported by the existing gateway interface.

The session records the exact scheme/host/effective-port origin. Top-level and
frame redirects outside it are cancelled, including redirects to the distinct
browser origin `localhost`. Changing the configured origin requires explicitly
opening a new session.

The integration also:

- blocks popup windows, external application URI schemes, and browser downloads;
- denies browser permission requests, including camera, microphone, and location;
- disables host objects, native web messages, developer tools, and default
  context menus;
- filters network resources exposed by WebView2 to the configured origin,
  including document and worker requests;
- permits local image blobs/data and corresponding same-origin WebSockets so
  that the existing screen console can operate;
- preserves the upstream console's JavaScript confirmation dialogs:
  [`web/console.js`](https://github.com/Garyu-tt/exoboot/blob/fbf9cde4ddf26039fd1df3af3aa38d9f5fca9781/tools/exoboot/web/console.js)
  uses `window.confirm` before its power actions.

These checks isolate the native integration. They are **not an OS network
firewall** and do not turn an untrusted local gateway into a trusted service.
No MEAPI key or native arbitrary-command capability is injected into the web
page. Certificate errors retain WebView2's default failure behavior; no override
handler accepts invalid certificates.

## Windows settings and credential storage

`platform::LoadSettings` / `SaveSettings` use a versioned UTF-8 settings file in
`%LOCALAPPDATA%\ExobootCompanion`. Load is bounded to 64 KiB, rejects duplicate or
malformed fields, and preserves the original file on parse failure. Strings use
strict UTF-8 and explicit escaping, so Russian paths and device names survive
round trips. Missing fields use documented defaults.

Save writes and flushes a randomly named sibling file, then publishes it with a
Windows replacement operation. Replacing an existing file uses a separate
backup; on a failed replacement, recovery files are retained and reported instead
of being deleted or blindly retried. No delete-then-rewrite sequence is used.

Autostart is separate from settings persistence. Only `SetAutostart` changes
`HKCU\Software\Microsoft\Windows\CurrentVersion\Run\ExobootCompanion` after a
Settings action. Its value is the quoted full EXE path followed by `--autostart`.
The real registry value, not an old settings-file flag, determines the displayed
state. Disabling it removes only this named entry.

The existing firmware credential is an owner-provisioned **32-byte binary key**.
`ImportAdminKey` requires that exact size; it does not interpret hex strings,
generate a key, modify the console, or claim to implement token pairing.
The key is protected with current-user Windows DPAPI and written to
`admin-key.dpapi`; `CRYPTPROTECT_LOCAL_MACHINE` is not used. Temporary plaintext
buffers are zeroed, noncopyable, and locked in memory on a best-effort basis.
Failure to load a protected key leaves the output buffer zeroed.
An absent key on a first run is an ordinary unpaired state, returned as `false`
with an empty error. A malformed blob, a DPAPI failure, or an access error remains
an explicit error.

`ClearAdminKey` removes only the local protected blob. The service layer must also
clear any loaded key from its `DeviceClient`. It does not revoke a console-side
credential, change a trusted-PC list, or securely erase historical disk sectors.
The original key file chosen by the owner is left untouched.

The native Open/Save dialogs support Unicode paths and do not modify the process
working directory or add credential paths to Windows Recent Files. A cancelled
dialog is distinct from a failed dialog.

Diagnostics export reads supplied metadata and operation logs only, never the
key store. It performs a second redaction pass for marked credentials, key-sized
hex strings, and URL query/fragment values, and writes a bounded UTF-8 report.
Callers still must not log raw keys, nonces, HMAC values, authorization headers,
or full request bodies in the first place.

## Required acceptance cases

These are verification gates, not claims that tests have run:

- Launch with and without WebView2 Runtime; verify a clear IPMI-only error.
- Open the real operator-provided loopback gateway and distinguish its real and
  demo device states; unreachable gateway must not become a connected console.
- Resize at 100%, 150%, and 200% DPI; switch pages during initialization; close
  the main window during environment/controller creation.
- Check top/frame redirects, popup, external URI, download and browser-permission
  behavior using a local fixture; no external browser may appear.
- Verify that native power confirmation inside the upstream console still asks
  the operator; do not exercise physical power/update operations automatically.
- Restart after theme/language/settings changes; test a Cyrillic path and invalid
  UTF-8 settings without destroying the original file.
- Exercise DPAPI round trip only in an isolated acceptance profile, with a test
  key; importing 31/33 bytes must fail and must preserve an existing credential.
- Toggle autostart explicitly and inspect only the app's named Run value.
- Export diagnostics and inspect that credentials and URL tokens are absent.

## Primary references

- [Microsoft: WebView2 distribution](https://learn.microsoft.com/en-us/microsoft-edge/webview2/concepts/distribution)
- [Microsoft: single executable distribution](https://learn.microsoft.com/en-us/microsoft-edge/webview2/how-to/static)
- [Microsoft: STA threading and reentrancy](https://learn.microsoft.com/en-us/microsoft-edge/webview2/concepts/threading-model)
- [Microsoft: secure WebView2 hosting](https://learn.microsoft.com/en-us/microsoft-edge/webview2/concepts/security)
- [Microsoft: Win32 WebView2 API](https://learn.microsoft.com/en-us/microsoft-edge/webview2/reference/win32/icorewebview2?view=webview2-1.0.3179.45)
- [Microsoft: CryptProtectData](https://learn.microsoft.com/en-us/windows/win32/api/dpapi/nf-dpapi-cryptprotectdata)
- [Microsoft: ReplaceFile failure semantics](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-replacefilew)
