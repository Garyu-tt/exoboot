# R22 Windows host discovery

Observed 2026-12-17 (Europe/Kyiv user context). This is read-only discovery, not Windows application validation. No Companion executable has been transferred or launched by this discovery task.

## Available route

**Desktop Alsalibi can reach the owner's Windows laptop.** Its connected receiver provides both a working terminal and an interactive desktop, so the earlier Yoda SSH difficulty does not block R22.

| Evidence | Observed result |
| --- | --- |
| `mcp__codex_apps__desktop_alsalibi_list_devices` | `DESKTOP-PUHG2PP`, online, Windows 11, receiver `2.6.18-rc3` |
| Exact canonical device ID | `dev_whuCadpo5GPcDxNy` |
| `mcp__codex_apps__desktop_alsalibi_device_health` | AMD64; interactive Windows session; capture/input/browser available; screen-recording and accessibility permissions true |
| `mcp__codex_apps__desktop_alsalibi_run_terminal` | Read-only PowerShell command completed with exit code 0 |
| OS / shell | Windows build `10.0.26300.0`, 64-bit OS; Windows PowerShell `5.1.26100.10248`; Console session; user-interactive true |
| Existing WebView2 Runtime | Registry reports Microsoft Edge WebView2 Runtime `159.0.4402.55` |
| `mcp__codex_apps__desktop_alsalibi_capture_screen` | Successful 1920 × 1080 capture; desktop is currently occupied by unrelated work; no mouse/keyboard/window actions were sent |
| Existing Companion profile | `%LOCALAPPDATA%\ExobootCompanion` does not exist at discovery time |
| Existing Companion process | `Get-Process -Name ExobootCompanion` returned no process |

The last two checks were made with one read-only PowerShell command, including directory and reparse-point checks. They must be repeated immediately before a later test launch; this document is not a permanent reservation of the profile or machine.

Other surfaces: Desktop Alsalibi lists `DESKTOP-JOTRA9K` (Windows 10) as offline. Yoda's `proxmox_vm_status({vmid:107})` reports `status: stopped`. The VM was not started or altered. The current Yoda `laptop_identity({})` attempt returned `INVALID_ARGUMENT`; that tool error is not evidence that the laptop is offline. No further retry was needed after the working Desktop route was established.

## Exact tool interfaces

- `mcp__codex_apps__desktop_alsalibi_run_terminal({device_id, command, timeout})`: Windows defaults to CMD; explicitly invoke `powershell.exe -NoProfile -NonInteractive -Command ...`. The discovered tool accepts a 1–120 second timeout. Use bounded calls, and inspect outcomes before repeating an uncertain action.
- `mcp__codex_apps__desktop_alsalibi_write_file({device_id, path, content})`: UTF-8 **text only**, replacing the named file. It is not a binary-upload API.
- `mcp__codex_apps__desktop_alsalibi_read_file({device_id, path, max_characters})`: reads text reports, logs and hashes.
- `mcp__codex_apps__desktop_alsalibi_capture_screen({device_id})`: captures the full screen; its current schema has no HWND, PID or window-crop parameter.
- `mcp__codex_apps__desktop_alsalibi_mouse_click`, `mouse_move`, `keyboard_key`, `keyboard_type`: available, but use only after a fresh observation confirms the intended Companion window. No input action was performed during discovery.

## Prepared transfer route — not executed

After the root agent provides the reviewed build, expected SHA-256 values and authorization to proceed:

1. Recheck the host, existing Companion process and application profile. Allocate a new, uniquely named directory under `%TEMP%`, such as `ExobootCompanion-R22-20261217-3eb8805d`; never overwrite a pre-existing test directory.
2. Preferred transport: if the root agent supplies an artifact-specific HTTPS download URL, use existing PowerShell `Invoke-WebRequest -UseBasicParsing -OutFile` to download only that artifact into the new directory. No new network service is required.
3. Text-only fallback: transfer the root-provided binary's Base64 representation with `write_file`, then decode it using existing .NET `System.Convert.FromBase64String` and `System.IO.File` APIs through `run_terminal`. For large files use uniquely named, ordered Base64 part files and a bounded manifest. The fallback has been checked against the tool schemas; no file-write round trip has yet been tested.
4. Compute Windows `Get-FileHash -Algorithm SHA256` for every EXE/fixture archive and compare with the root's expected values **before execution**. Extraction is limited to the hash-verified fixture bundle created by this project, into the new test directory.
5. Execute the two offline test EXEs first and capture their individual exit codes and stdout/stderr. They require no compiler or SDK. Run the application only after the root authorizes that stage.

Only root-provided built binaries and test fixtures are in scope. There is no plan to install a runtime, compiler, SDK, Python, Node.js or other build dependency on the laptop. The already installed WebView2 Runtime is available for the later IPMI runtime check.

## UI isolation for later R22

Launch the exact hash-verified Companion path and retain its returned PID. Verify that the PID's executable path matches the new test directory, then obtain that process's main HWND. All later window actions must target that PID/HWND or its descendant controls. Do not reuse another existing Companion process, send global keyboard input without checking focus, or close unrelated windows.

The Desktop plugin currently exposes only full-screen capture. If window-only evidence is required, use the intended HWND's bounds from the existing Windows UI Automation/.NET assemblies and copy only that verified visible rectangle with `System.Drawing`; first verify that the window is visible and not covered. Loading an existing assembly does not require C# source compilation. Do not use `Add-Type -TypeDefinition`, install tools, bypass a locked desktop, or claim the plugin has an unsupported window-capture parameter. If a reliable isolated capture cannot be obtained, report that limit and retain the full-screen tool capture only as transient evidence rather than saving unrelated content.

The initial application launch may create its own `%LOCALAPPDATA%\ExobootCompanion` directory. Do not import a real key, select a physical console, enable autostart, trigger an update or operate another project's files as part of this UI smoke test. Profile/process state must be rechecked before cleanup; remove only artifacts demonstrably created by this test, when cleanup is explicitly part of the authorized validation procedure.

## Status

**R22 is actionable through the paired Windows laptop once the root supplies the reviewed EXE and test artifacts.** Current evidence establishes connectivity, execution capability and display availability only. It establishes no Companion startup, UI, protocol, package-test or hardware result.
