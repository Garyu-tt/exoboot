# R22 Windows validation

## Offline executable tests — PASS

Executed on 2026-12-17 at approximately 00:34 Europe/Kyiv. Raw host timestamps are retained as `2026-12-16T22:34:51Z` in the evidence files.

The root agent explicitly authorized transfer and execution after R20 and the server compilation of the two test binaries. The tests ran on the owner's paired **DESKTOP-PUHG2PP**, Windows 11 AMD64, OS build `10.0.26300.0`, through Desktop Alsalibi. Existing Windows PowerShell was `5.1.26100.10248`. No compiler, SDK, runtime or development package was installed on the laptop.

| Windows executable | Actual exit code | Actual stdout | Elapsed process time |
| --- | --- | --- | --- |
| `ExobootProtocolTests.exe` | **0** | `MEAPI protocol: 598 checks passed` | 93 ms |
| `ExobootPackageTests.exe` | **0** | `PASS: 4 accepted, 12 rejected, 512 boundary cases; SHA256 vector` | 66 ms |

Both stderr streams were empty. Elapsed times include process startup and are observations from one run, not a benchmark. Protocol process PID was 18412; package process PID was 19036. Both processes exited normally.

### Executed binary identity

`ExobootProtocolTests.exe`:

- Size: **1,462,784 bytes**.
- SHA-256: `e8f2ed336132ad3df87bf73716f53a85d1e53edd71cb2c9fbb7f9c1352700c34`.

`ExobootPackageTests.exe`:

- Size: **1,610,240 bytes**.
- SHA-256: `5c6b629d2832e9e522d38358e4927aa852fc6f65ffca9e8f71efa461ff040ef5`.

The source EXEs were checked against the root-provided sizes and digests before bundling on mirbi-linux. Their Windows digests were checked after extraction and again immediately before each process was started.

### Transfer and isolation

The server bundle was created outside the source tree in:

`/srv/mirbi/memory/projects/exoboot-companion-20261217-3eb8805d/qa-transport-20261217-3eb8805d`

`offline-tests.zip` is 979,846 bytes with SHA-256:

`d09e10110b17c2cc4a048d350a2ce5593af21c5fb88ae24472ec80c0ec30b7ad`.

It contains only the two test EXEs and sixteen synthetic fixture ZIPs. Ten Base64 text parts were transferred using `mcp__codex_apps__desktop_alsalibi_write_file`, decoded with existing .NET APIs, checked and extracted using existing PowerShell. All eighteen extracted files matched their recorded size and SHA-256. No arbitrary ZIP supplied by another party was extracted as part of this transfer.

Windows work was restricted to a newly created directory:

`%TEMP%\ExobootCompanion-QA-20261217-3eb8805d`

The destination did not exist before creation; the script refused overwrite. Before testing, `%LOCALAPPDATA%\ExobootCompanion` was absent and no `ExobootCompanion` process existed. The profile remained absent after the offline tests. The test directory and logs are retained for the next authorized R22 step.

### Saved evidence

Raw tool transcripts and read-back Windows report/log text are preserved under `review/windows/`:

- `offline-test-results.json`: process IDs, UTC timestamps, hashes, exit codes and captured streams.
- `transfer-verification.json`: all eighteen verified Windows files and the bundle digest.
- `bundle-manifest.json`: the server's archive, part and member identities.
- `ExobootProtocolTests.exe.stdout.txt` / `.stderr.txt` and `ExobootPackageTests.exe.stdout.txt` / `.stderr.txt`: individually read back from the Windows files.
- `desktop-runtime-tool-result.json`, `desktop-transfer-tool-result.json`: complete tool receipts.
- `transfer-command.ps1`, `test-command.ps1`: the inline PowerShell commands used. These copies are documentation; no PowerShell execution-policy setting was changed.

The text-file connector normalizes displayed line endings. Complete tool receipts retain the returned JSON escaping. No test output was synthesized from the Linux runs.

## Scope of this result

This Windows run validates the compiled portable MEAPI codec tests and archive parser/SHA-256 tests on native Windows. It exercised the Windows BCrypt package-hash path. All package inputs were deliberately synthetic and nonbootable.

It did **not** launch the main application, open USB, select a physical console, import a management key, run a firmware update, inject a payload, operate power controls, start a gateway or establish hardware acceptance. No other window, VM or project was changed.

## Initial main-application observation — investigation, not acceptance

The root supplied the first main EXE after build attempt 04 succeeded, with source-review digest `760b3278e571db8cce96bcb66c68d47f0d726ca02afcbf80b891c695325850ad`.

- Executable size: **1,482,752 bytes**.
- SHA-256: `677c4d5778fde97d4b05492607d061cbf2e3aa1e324badd174a4dd4a83ba2edb`.
- Windows path: the new QA directory's `main\ExobootCompanion.exe`.
- Launch: `2026-12-16T22:41:30.0559842Z` (00:41:30 Europe/Kyiv).
- PID **22276**, main HWND **6948726**, class `ExobootCompanion.NativeWindow`.
- Initial input-idle and responding checks were true. The profile did not exist before launch and no other Companion process existed.

The hash was verified on the server and Windows before execution. The initial UI Automation tree exposed the twelve expected navigation controls with Russian names. The actual window rectangle was `222,15,1475,1000`; `System.Drawing.Graphics.FromHwnd` reported **120 DPI (125%)**. No global DPI setting was changed.

Two runtime findings were reported immediately to the root and UI agent. The second finding's initial product attribution was later corrected by the build06 harness investigation below:

1. The native window title and UI Automation name were empty despite the requested title. Source review identified the direct `TRUE` return from `WM_NCCREATE`, bypassing the default native initialization path, as a candidate cause to correct and retest.
2. The owner-drawn navigation buttons had `ClassName=Button`, `ControlType.Pane` and no supported UI Automation patterns. They did not expose `InvokePattern`. `SetFocus()` reported that the target could not receive focus even when subsequent observation found the control focused. This was initially reported as a possible accessibility defect. The later confirmed PowerShell client-provider initialization failure means the initial tree alone cannot establish a product accessibility defect. The native caption finding was independent.

The first capture attempt refused to save because sampled window coordinates belonged to another process. After activation/focus attempts directed only at the verified Companion PID/HWND/control 1000, five sampled points belonged to PID 22276. Only then was the window's inset rectangle saved as `windows/01-startup-ru-system.png`; no unrelated desktop screenshot was saved. The source image is 67,935 bytes.

### Unexpected USB-connected state

The saved window image unexpectedly displayed `Подключено по USB`, `Exoboot Remote` and an SD-unmounted status. No Connect action was issued in the recorded test sequence. Its only UI-changing operations before the image were `WScript.Shell.AppActivate(22276)`, `WindowPattern.SetWindowVisualState(Normal)` and `SetFocus()` on the main window / navigation control 1000. There was no mouse click, keyboard input, UIA Invoke, direct MEAPI call or command-dispatch injection by this test sequence.

The agent immediately requested an orderly close of the verified window through `WindowPattern.Close()`. The process exited. A later read-only process check returned no Companion process. The test was stopped rather than making additional console observations.

The created profile was then read without modifying it. Its byte-preserving evidence proves that the application recorded a connection:

- `operations.log`: startup at **00:41:30**, then `Подключено по USB` at **00:43:57**. Size 229 bytes; SHA-256 `ee45cfec43f7eae73ffb91100978377eb0ef345af79b90e64ec04fe98377a6ec`.
- `settings.ini`: written at `2026-12-16T22:43:57.3235240Z`, with `auto_reconnect=1` and a persisted WinUSB interface under the Exoboot GUID, VID `1209`, PID `0001`. The complete path is retained in the raw settings evidence. Size 255 bytes; SHA-256 `29b12600220e5a3d1ce4234b84d5fde2f0aa572090204ccaf4a6f0d81142dfcf`.

The cause is **unattributed**. The UI and service source audits found ConnectDevice only in the USB Connect click path or a retry of an already saved selection; no focus-to-connect path was found, and the profile was absent at startup. The operation log does not record action origin, so it cannot distinguish an operator action from another source. An operator action is possible but is not asserted. The screenshot/log do not establish the physical device's identity, hardware acceptance, or a successful/failed physical Switch test. They do mean that transport activity cannot be ruled out for this initial main-app observation; it would be inaccurate to describe the complete main-app run as proven offline.

The raw baseline receipts, UI tree, rejected/accepted capture checks, close result and byte-preserving profile copies are saved under `windows/baseline-*`. The earlier text connector's rendering of Russian log bytes was not used as evidence of an application encoding defect: the saved bytes decode as valid UTF-8.

### Follow-up gate

The root is adding a process-wide `--offline` mode that prevents USB discovery/open/reconnect and skips key loading for QA. The next UI run must use that mode. The persisted selection was not cleared or overwritten by this investigator.

Further GUI acceptance is pending the updated, reviewed executable with the title/accessibility fixes and the user's latest navigation/branding requirements (at most five items per navigation level, actual Exoboot assets and palette). The remaining tests cover navigation, Russian/English UI, light/dark settings and persistence, fixture ZIP validation with installation disabled, tray behavior and diagnostic export to a Cyrillic path. WebView2 embedding with a synthetic loopback page must remain distinct from live-console IPMI. No new EXE was launched during the read-only investigation.

Physical Switch acceptance and autonomous 60-second recovery remain unperformed and are not implied by either the successful offline executable tests or this interrupted main-application observation.

## Build06 isolated offline functional baseline — completed

**This is a functional baseline, not final UI acceptance.** The later user requirement for three permanent columns, exactly five full-height root items and the common Zephyr/Exoboot registry supersedes build06's navigation presentation. The unchanged backend results can be retained with this binary identity; the next UI revision needs a fresh layout/navigation pass.

The reviewed source was commit `1607c3f`, R20 digest `0fa0e2091da9ca2633dac072056c341b437852a6435c16ec4d81e0fb73b65476`. Root reported server build06 and its clean rebuild byte-identical; the Windows run independently verified the transferred EXE:

- Size: **1,583,616 bytes**.
- SHA-256: `56b3db7413b76d01d011097fd0af6464608c739bbbab9f0553437a5a6af70fb4`.
- Windows EXE: `%TEMP%\ExobootCompanion-QA-20261217-3eb8805d\visual-build06\app\ExobootCompanion.exe`.
- Required process arguments: `--offline --offline-profile visual-20261217-3eb8805d`.
- Separate data directory: `%LOCALAPPDATA%\ExobootCompanion-QA-visual-20261217-3eb8805d`.

Execution took place on the same Windows host on 17 December 2026, approximately 01:22–01:51 Europe/Kyiv (raw receipts retain UTC dates of 16 December). First owned PID **6424**, HWND **3999430**, started at `2026-12-16T23:22:47.4332162Z`. It was closed normally for settings-persistence validation. The second owned process was PID **21160**, HWND **27985600**, start time `2026-12-16T23:33:29.6878415Z`, start ticks `639330608096878415`.

All target operations verified the recorded process path, start ticks and window owner. The second process's EXE digest was verified again before its final normal close. No operations targeted the separately observed older PID6480. Its later absence is only an observation; this test did not terminate it.

### Functional results

| Check | Observed result and scope |
| --- | --- |
| Native caption and responsiveness | **PASS:** title and UIA name were `Exoboot Companion`; window class was `ExobootCompanion.NativeWindow`. |
| Standard button accessibility | **PASS with corrected harness:** actual Button controls exposed their names, focusability and InvokePattern after the UIA provider fix below. |
| Navigation | **PASS for build06 only:** all twelve pages reached through actual InvokePattern. Root had four items; System and Platform each had four visible entries including Back, Administration five, Companion three. This is superseded presentation, not acceptance of the latest five-root design. |
| DPI/layout observation | Actual device DPI **120 / 125%**. Dark dashboard and English light settings screenshots had no visible clipping in independent source/UI review. Only the owned window was restored/maximized; global DPI was unchanged. Other DPI values remain untested. |
| RU/EN and dark/light | **PASS:** English/light and Russian/dark were selected through native controls and persisted. Screenshot03 records English/light; screenshot04 records Russian/dark. Follow-Windows selection was exercised in an interrupted harness call, so reliable persistence of that specific choice is not claimed. |
| Console theme intent | **PASS for honest unavailable state:** intent could be enabled/disabled and persisted. No live console palette was reported as synchronized in offline mode. This does not test the later real theme event integration. |
| Guest mode and persistence | **PASS:** checkbox2106 enabled Guest, setting `guest_mode=1` persisted, and the relaunched process restored it. Guest disabled IPMI and auto-reconnect controls. Turning Guest off permitted synthetic IPMI opening while immutable offline mode continued blocking USB and pairing keys. |
| Offline boundaries | USB discovery/open/connect and credential actions were disabled in the owned QA process. Its operation history contained no USB connect operation. Autostart remained blocked and the ordinary Run entry absent. |
| Valid synthetic package | **PASS:** `valid-native.zip` was chosen using the owned native file dialog and checked through the UI. Integrity passed; compatibility/authorship remained unconfirmed and **Install stayed disabled**. |
| Invalid synthetic package | **PASS:** `reject-magic.zip` was rejected with `Nyx image has no expected GCTC magic`; **Install stayed disabled**. No install action was issued. |
| Cyrillic export path | **PASS:** native Save dialog exported `Экспорт\Диагностика-QA.txt`; byte-preserving readback proved valid UTF-8 content. |
| WebView2 embedding | **PASS, synthetic only:** a temporary owned loopback server's fixed HTML page appeared as a child Document inside Companion. No live console gateway, external browser or physical console was used. |
| Guest transition while WebView open | **PASS:** enabling Guest removed the embedded Document and disabled Open IPMI. |
| Tray lifecycle | **PARTIAL:** enabling minimize-to-tray, closing the owned window, keeping its process alive, and restoring through its own tray notification callback succeeded. Actual Explorer tray-icon click and its context-menu Exit were not tested. |
| Normal exit and idle observation | **PASS:** final owned WindowPattern.Close ended PID21160 within5s; see measurements and final-state receipt below. |

The valid fixture was 796bytes, SHA-256 `b1758ad0d167f830e4b0ec34d613133ac1f5f5aa52a8e8fd612ded22eb9b3397`. The invalid magic fixture was 794bytes, SHA-256 `d5b9eaf3c686c9dfd37f6a0e6c3aa592ba508b01e7409806458b737844c0de24`. These are intentionally synthetic, nonbootable archives from the previously verified offline-test bundle.

### UI Automation harness finding

The existing Windows PowerShell/.NET UIA client initially exposed all standard controls as generic Pane elements. Loading the built-in `UIAutomationClientsideProviders` assembly and registering its public table first threw `NullReferenceException` inside `MS.Internal.Automation.ProxyManager.LoadDefaultProxies()`. A second registration in the **same PowerShell process** succeeded; reacquiring the elements then returned Button/InvokePattern for native navigation and action controls.

No C# compilation, SDK installation, external provider, OS registration or application patch was used for this fix. It only initializes the existing .NET clientside providers in the current test process. `windows/visual06-proxy-confirmed.json` preserves the corrected result; `UIA_HARNESS_FINDING.md` contains the independent source investigation. The initial build04 Pane observation cannot independently prove an application accessibility bug because it used the same affected harness.

Some rejected screenshot attempts detected another process at sample points and saved no image. Captures were only permitted after the sampled rectangle belonged to the owned app, or, for the embedded WebView child, after following its UIA ancestry to the verified owned root HWND. No screenshot of another application was saved.

### Synthetic WebView2 test and cleanup

The test used an existing PowerShell/.NET `TcpListener`, a fixed HTML response and an automatically assigned loopback port. It did not compile C# or change execution policy. The script had a 180second deadline plus an explicit stop file.

The server was PID **22400**, started at `2026-12-16T23:41:00.1843Z`; its endpoint was `http://127.0.0.1:64504/synthetic-webview-test`. WebView2 exposed the Document title **Exoboot synthetic WebView2 check** and renderer PID1780. Its ancestry was verified to the owned Companion HWND before screenshot06. The page explicitly states that it is synthetic and not a console, firmware or IPMI gateway.

Guest activation closed the Document. The server stopped at `2026-12-16T23:42:22.0956Z` after the stop request, with one successful response and one recorded failed request; the failed request's cause is not inferred. Final checks found no PID22400. The retained QA URL points to this stopped test endpoint.

The helper's Linux LF SHA-256 was `220214a765817c657b3c24f527a2d3f52b2e26d5a2ad5e9b7016e701f49ebd6e`. Desktop text transfer changed line endings to CRLF, giving Windows hash `540cb9b391695f60ac01135a91fe20aba40f74e510e333f2d4f299c6cfb31154`. Normalizing the Windows text to LF reproduced the expected source digest before execution.

### Export, idle measurement and final state

The Cyrillic export was **1,359bytes**, SHA-256 `95ef0d7cd6ca06e3069ad9ef0a812e3873ebddcdcf99a666460cbcd3a4bd5453`; the exact bytes are retained as `windows/diagnostics-cyrillic-export.txt`. It states that physical-device acceptance was not performed and autonomous 60-second rollback was not available. No management key was loaded or exported by the isolated offline process.

At `2026-12-16T23:48:56.3103450Z`, a single **5,004.7854ms** idle interval recorded **0ms CPU delta**, working set **134,823,936→128,860,160bytes**, private bytes **71,393,280**, and `Responding=true`. This is one short sample, not a sustained performance or memory-leak claim.

Before final close, the QA profile was preserved with **Russian, dark, Guest on, theme-sync intent on, minimize-to-tray off**, no preferred device and no autostart entry. Auto-reconnect preference remained saved as1 but was inactive under both Guest and immutable offline gates. The ordinary user's settings stayed byte-identical throughout this QA sequence: SHA-256 `29b12600220e5a3d1ce4234b84d5fde2f0aa572090204ccaf4a6f0d81142dfcf`.

At `2026-12-16T23:51:12.5115661Z`, identity-verified PID21160 was closed through its own `WindowPattern.Close()`. It exited within5s and was absent afterward. An application exit code was not captured, so no numeric exit-code claim is made. `windows/visual06-final-close.json` preserves identity, digest, close method, profile contents and unchanged normal-profile hash.

### Build06 evidence index and remaining acceptance

Raw receipts are under `windows/visual06-*.json`. The sequence includes transfer verification, launch, provider diagnosis, all-page navigation, theme/language changes, Guest persistence close/relaunch, both package checks, Cyrillic export, synthetic WebView lifecycle, tray callback, idle measurement and final close. Failed or interrupted harness attempts are retained; final state was observed before any subsequent action, rather than blindly repeating a timed-out mutation.

Window images: `02-dashboard-dark.png`, `03-settings-light-en.png`, `04-guest-dark-ru.png`, `05-package-validation.png`, `06-webview-synthetic.png`. These depict build06 only and must not be presented as the final three-column redesign.

A bounded filename-only search for the missing R00 ZIP in laptop Downloads/Desktop/Documents visited seven directories before stopping with 82 queued. No match was returned, but the search was **incomplete** and does not prove absence. Its receipt is `windows/r00-laptop-search.json`; no unrelated file contents were read.

Still unperformed: final three-column/five-root UI acceptance, actual shell tray-icon/context-menu interaction, alternate DPI/accessibility technologies, live MEAPI/USB/Wi-Fi/pairing/theme-event integration, physical Switch acceptance, installation and autonomous60second rollback. The console was not flashed. No Windows compiler, SDK or package was installed, no global DPI or VM state was changed, and no parallel project window was operated.
