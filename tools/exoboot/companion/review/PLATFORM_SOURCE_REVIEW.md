# R20 independent review: Windows platform and embedded IPMI

Reviewed by the root integration author on 2026-12-17. The desktop_services
agent authored these files; this review read their full implementations and
public interfaces in `platform.cpp`, `platform.hpp`, `webview.cpp`, and
`webview.hpp`, plus the resource/build integration and caller lifetime.

## Decision

Source review passes for the first isolated Windows preview build. Runtime
validation is a separate stage. No executable, Windows request, or physical
console test is claimed by this report.

## Checked behavior

- Settings and diagnostics use bounded files and sibling temporary files, flush
  before publication, and preserve recovery files after an uncertain replacement.
  Windows Run-key autostart changes are explicit user actions only.
- Imported owner credentials are exactly 32 binary bytes. DPAPI protects their
  stored form for the Windows user. Temporary plaintext buffers and LocalAlloc
  results are wiped on scope exit. VirtualLock is best effort; the code does not
  promise protection from a process already running as the same Windows user.
- Missing local credentials are an ordinary unpaired state. Corrupt credentials
  and access errors still produce an actionable error.
- UTF-8 conversion validates its input. Error-reporting conversion failure does
  not throw a second exception through a platform error boundary.
- Loopback URL parsing rejects credentials, encoded authorities, backslashes,
  control characters, unsupported schemes, non-loopback hosts and invalid ports.
  localhost is normalized to 127.0.0.1 before initial navigation. The default
  gateway port is the actual upstream value, 8765.
- WebView creation and layout stay on the COM STA/UI thread. Completion handlers
  retain state but close clears the owner callback before asynchronous completion
  can outlive AppServices. Removing registered handlers breaks reference cycles.
  Closing the host UI closes the WebView before destroying its HWND.
- The official pinned x64 loader is embedded as resource 101, extracted atomically
  into the private application directory, verified by SHA-256, opened without
  write/delete sharing, and loaded by absolute path. Its read handle remains held
  for the lifetime of the module. No current-directory or PATH DLL search is used.
- Generated C vtables come from the pinned Microsoft header. The source uses no
  guessed COM layouts or MSVC-only UUID helpers. The desktop_services author
  independently matched all 13 referenced WebView IIDs to definitions in that
  exact header; IID_IUnknown is supplied by the Windows libraries.
- Same-origin navigation and supported resource events are checked. New windows,
  downloads, permission grants and external URI launches are denied. No host
  object or privileged native web-message bridge exists. Native JavaScript
  confirmation dialogs remain enabled because the actual IPMI page uses them.
  These event checks are not represented as an OS network firewall.
- Page-load success comes from NavigationCompleted and HTTP status when available;
  it is explicitly distinct from physical console availability. Missing or old
  WebView2 Runtime, failed COM results, and process failure have explicit states.

## Fixes reviewed

The BCrypt object-size result is checked before allocation, including returned
byte count, nonzero size and a 1 MiB upper bound. Missing key files no longer
produce a false startup warning. Null success results from COM creation are
treated as errors. The official SDK's IID definitions were verified before
considering redundant hand-written definitions; no duplicate GUID source was added.

## Remaining qualification

The Windows compiler must still validate ABI/header compatibility. DPAPI, file
replacement failure recovery, screen-reader behavior, WebView navigation policy,
real IPMI gateway rendering, and device interactions need runtime acceptance.
This review neither enables firmware mutation nor approves a final hardware release.
