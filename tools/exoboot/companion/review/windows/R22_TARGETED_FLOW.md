# Targeted R22 flow for the isolated offline profile

Prepared 2026-12-17. This is an execution plan, not a passed-test record.

## Admission

Build05 was transferred and hash-verified but never launched. Preflight found an independently started old preview, PID 6480, so the next run must wait for the reviewed build06 profile-isolation change. The old instance is outside this test: do not focus, close, click or change its profile.

Launch only the root-provided SHA-256-verified executable with `--offline --offline-profile visual-20261217-3eb8805d` after that interface is reviewed. Use a new QA transport/application directory. Assert the new profile path is a separate sibling of the ordinary profile before launch. Capture hashes of the ordinary settings before/after as read-only evidence; do not restore or overwrite ordinary settings if another operator changes them.

Each UI action must reacquire the process by the launch receipt's PID, then verify start time, executable path, main HWND and UI Automation root ProcessId. Use only descendants of that root or an explicitly identified dialog owned by that process. Do not infer ownership from caption alone. Stop inputs on uncertain focus/ownership. Never use a compiler, SDK installation, C# Add-Type source compilation, global DPI changes or physical-console operation.

## Sequence

1. Launch admission and native shell: capture exact command line, executable digest, PID/start time/HWND, responding state, native class, caption and available UIA patterns. Confirm title `Exoboot Companion` and native buttons exposing Button/Invoke. Record actual DPI without changing it.
2. Navigation: inspect root and every section before invoking. Verify at most five visible navigation items per level, counting Back; enumerate all twelve leaves and confirm the selected label/body controls. Record actual IDs, names and visibility, not a static source-only assertion.
3. Offline boundary: Connections must show no active console and disabled discovery/connect; Pairing import/clear must be disabled. No keyboard/mouse/Invoke action will target these disabled hardware/credential controls. Check the QA log for the offline startup message and absence of new connection requests.
4. Settings: select English, Russian, Light, Dark and Follow Windows through supported combo patterns where present. Capture Light and Dark screenshots. Toggle console-theme intent off/on and verify it does not report a synchronized console palette. Autostart remains disabled/off in QA. Leave final language Russian and theme Dark.
   After the separately reviewed guest-mode delta is included, also toggle its real checkbox, observe its label/restrictions, and verify persistence by relaunching the same isolated offline profile. Test guest restrictions without opening a USB device. Guest mode and the immutable process `--offline` guard must remain distinct: changing guest intent must never enable hardware/credential access in this QA process. Embedded IPMI testing is allowed only with guest intent off; guest mode must refuse/close that gateway surface.
5. Updates: open the project's existing synthetic valid fixture through the native file chooser, validate, observe integrity result and disabled Install. Repeat with one known invalid fixture to confirm actionable rejection. No install request is authorized.
6. Diagnostics: export via the native Save dialog into a unique Cyrillic path under this QA directory. Verify file existence, UTF-8 content and the explicit physical-acceptance/rollback limitations; retain exported bytes and SHA-256.
7. WebView embedding: optionally run an explicitly named, short-lived synthetic HTTP page on an ephemeral loopback-only port using existing PowerShell/.NET TcpListener. The handler serves fixed test HTML, no console commands or forwarding, and has a bounded lifetime. Enter that exact URL in the app, capture embedded content, then stop/clean up the owned server. Never navigate to the saved live gateway/default address for this test.
8. Tray/lifecycle: enable minimize-to-tray in the QA profile; close only the owned window, confirm its process remains, and use the uniquely identified Companion tray icon/menu to restore. If icon ownership cannot be established, record that limit and avoid broad shell inputs. Reset QA tray preference and close only the owned instance normally.
9. Persistence and idle: relaunch the exact EXE/arguments into the same isolated profile and verify RU/Dark and expected intent/tray settings. Measure the owned process's CPU delta and working set over a short idle interval; retain elapsed interval and process identifiers. Close normally. Confirm no owned test listener remains.

## Evidence

Preserve raw command/receipt JSON under `review/windows/visual-*` and summarize actual outcomes in `review/WINDOWS_VALIDATION.md`. A timeout is not a failed or successful action until live state is inspected; never replay an uncertain file dialog submission, launch or setting mutation blindly.

Screenshots must contain only this test's window. Obtain bounds from UIA, verify visible sample points belong to its process, then use existing System.Drawing to capture only the inset window rectangle. If another window covers it, do not save unrelated pixels; activate only the owned window using its supported native/UIA mechanism and recheck before capture. Retain image dimensions and SHA-256 with the receipt.

The existing 598-check protocol and package EXEs are unchanged and will not be rerun for this UI delta. Hardware acceptance, live theme retrieval, real USB reconnect and autonomous firmware rollback remain outside R22.
