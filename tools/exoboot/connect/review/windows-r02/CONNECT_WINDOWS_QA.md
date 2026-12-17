# Exoboot Connect R02 — Windows qualification record

Recorded on 2026-12-17. This is a cumulative, bounded Windows check, with every result tied to the binary that was actually executed. **The unchanged final R02 attempt05 binary now passes the targeted physical ComboBox regression: both lists stay open across observer refresh, cancel and commit correctly, and preserve Tab/caption behavior. Normal background startup also passed. Physical tray interaction remains unqualified because the exact icon-geometry guard stopped before the first click. Every owned process was closed and ordinary profile/autostart preservation passed.**

The original input-held checkpoint is retained below as history. This follow-up executes the same `ba580454…` binary; it does **not** qualify the separately edited R03 application sources or a future build.

The accompanying machine-readable record is [connect-windows-qa.json](connect-windows-qa.json). It deliberately omits user names, absolute Windows paths, process identifiers and unrelated desktop content.

## Final candidate identity

| Item | Recorded value |
| --- | --- |
| Application | `ExobootConnect.exe`, 1,470,976 bytes, PE32+ x86-64 |
| Application SHA-256 | `ba5804546a9bd42b3900e30f444229b8f6a08d9e82219d41a5ff36ca9dfcc851` |
| Reviewed `src/app.cpp` SHA-256 | `f8ff8ee52e3f026f67bbae10dfe814e72a567ed38a5f7a66b81eb274263cc915` |
| R20 gate SHA-256 | `c12568163efe5cc3ed9a536cd20192498698df71a9074805ff0a19d5d93e88bb` |
| Windows launch | `--offline`, isolated executable directory, no ordinary profile |
| Actual observed DPI | 120; no system DPI change |

Two independent server builds, attempts05 and06, produced the same application and test executable bytes. Their evidence is in [attempt05-06-reproducibility.json](../server-build/attempt05-06/attempt05-06-reproducibility.json). That build result does not establish Windows GUI acceptance.

## Core suite: PASS on the exact unchanged test executable

`ExobootConnectTests.exe` (1,511,424 bytes), SHA-256 `a378b709800d3ce25efddf1d404e60c05ba017244804496009949693b2c77008`, ran on Windows and exited **0**. Its output was `Connect core: 498 checks, 0 failures`, with empty stderr. The test executable in the final builds is byte-identical, so it was not needlessly executed again.

These are synthetic state, parser and URL-guard tests. They do not establish a real signed console session, hardware discovery, HTTP gateway operation, taskbar integration or notification delivery. The private execution receipt is retained with SHA-256 `68cff309a0ff5140959a6a90ad2f8b28f49510a02bb3dc1d75234095c398453b`.

## Historical GUI checks and actual findings

### Attempt02: `c5d54ac09ee233f2939b84fa859e0ec314d1fa88ff1898aee70f553086e783c4`

The earlier, 1,469,440-byte application was exercised offline on all four pages: Status, Devices, Notifications and Settings. Russian/English, Obsidian/Daylight, native ComboBox expansion and selection, native checkbox Toggle, and a physical Guest checkbox click were observed. Open, Refresh and autostart were disabled. A nonnumeric `localhost` address was rejected; restoration of the original numeric loopback address was accepted without making a network request.

The actual initial window was 850 × 775 physical pixels. A requested 700 × 620 resize was clamped to 775 × 775. These observations do **not** qualify a short monitor work area or 200% DPI.

Two concrete defects were preserved and corrected in later source revisions: caption controls exposed glyphs through native HWND text/UIA Name, and application-level Escape handling could exit while a ComboBox had focus. The failing initial keyboard harness is retained; it is not counted as successful Tab acceptance. The attempt02 process exited, and its before/after ordinary profile and autostart guard passed.

### Attempt03: `1765cbc5a61c6ee310810c548bb4eefe483f5f3d44cb7fd86ae1e86d10c7ee5f`

This separate, 1,469,440-byte application passed the targeted caption checks. Native HWND text and UIA names matched `Minimize window`, `Maximize window` and `Close Connect`; Russian semantic names were also observed. Physical maximize changed the accessible action to `Restore window`, physical restore changed it back, and physical minimize succeeded. Restoring only the owned window through `ShowWindow` was a test setup action, **not** a tray-restoration test.

A physical Theme arrow click followed by a guarded single Escape closed the native popup, preserved Obsidian and left the application running. A separate guarded Tab reached the visible Language ComboBox.

A further meaningful test exposed a different defect: after one physical arrow click, the popup was expanded at 128 and 514 ms, then collapsed at 1,610 and 2,812 ms. Focus and foreground remained in the owned application throughout; no keyboard input was sent, and the button was released. Source inspection connected this to periodic observer presentation updates. The final candidate contains the reviewed fix that defers ComboBox presentation while an open-list transaction is active and distinguishes commit from cancellation. That fix was subsequently exercised successfully on the unchanged final candidate during the follow-up below.

The attempt03 process was closed through its verified Close control. Ordinary profile and autostart state remained unchanged. Historical safe captures from attempt02 are retained separately and are not labeled as final-candidate screenshots.

## Historical final-candidate input-held checkpoint

The transferred archive and its sole executable were verified against exact length, SHA-256 and an allowlist before launch. The executable started with `--offline`, exposed the expected offline window class, and was responding. The initial in-memory choices were Obsidian and Russian; caption controls exposed native Button/Invoke semantics. These are startup observations, not completion of the pending physical tests.

The prepared regression stopped before its first physical click or key. Its raw receipt records an empty `Steps` array and `Owned point or preheld button guard refused click`. An independent read-only check at **03:59:19 UTC** obtained signed `GetAsyncKeyState(VK_LBUTTON) = -32768`: the high bit was set and the low bit was clear. This was a currently held button, not merely the API's low-bit “pressed since last call” indication. `GetGUIThreadInfo` for the owned application thread showed mouse capture owned by the application, no move/size flag, and no foreign capture. That check sent no input and did not activate any window.

No compensating mouse-up was injected. At that checkpoint, both ComboBox regression and normal tray interaction were recorded as `NOT_RUN_INPUT_PREHELD_GUARD`. Neither was counted as passing. The later authorized follow-up below supersedes the ComboBox status while preserving this refusal as historical evidence.

### Historical input-held cleanup and profile guard: PASS

The final bounded read-only check at **04:10:37 UTC** still returned signed `VK_LBUTTON = -32768`, with high bit set and low bit clear. The exact application hash, executable path, process start time, `--offline` command line, window class and owning process were verified before posting **one `WM_CLOSE` only to the owned offline window**. `WaitForExit(5000)` confirmed process termination. No global input, mouse-up or window activation was sent. An application exit code was not available from the process wrapper and is not asserted as zero.

Before/after snapshots matched, and matched the preserved historical guard: ordinary Companion settings retained the same SHA-256, the normal Connect directory and settings file remained absent, and both applications' autostart registry values remained absent. No profile content was restored or overwritten. That checkpoint left no QA-owned process and had not launched normal-mode Connect. The later normal probe and its cleanup are documented separately below.

The first final-candidate screenshot attempt refused capture because its boundary was occluded. That failure is preserved. The later image below is a new guarded capture of the actual same final binary, not a substituted historical screenshot.

## Authorized follow-up on the same binary

A fresh read-only preflight at **04:29:38 UTC** found no Connect process. The exact executable size and SHA-256 matched. `VK_LBUTTON` was `1`: its current-state high bit was clear; only the historical low bit was set. All sampled mouse/modifier high bits were clear, and the foreground thread had no capture. The old PID was not reused. A new process launched with `--offline` and default Obsidian/Russian choices.

### Physical native ComboBox regression: PASS

| Native control | Expanded samples after physical arrow click | Cancellation | Explicit commit |
| --- | --- | --- | --- |
| Theme | 120, 1,124, 2,227 and 3,316 ms | Down selected Daylight; Escape restored Obsidian | A new open, Down and Enter committed Daylight |
| Language | 107, 1,110, 2,226 and 3,320 ms | Down selected English; Escape restored Russian | A physical click on the observed English list item committed English |

All samples retained the expected owned foreground and focus. Tab moved from Theme to Language, then from Language to the first navigation control. Russian and English semantic caption names were exposed by native Button/Invoke controls. Autostart remained disabled offline. The bounded harness completed all six steps with exit 0 and the left button released. This closes the observed old-binary popup-refresh defect for **this exact final R02 binary**.

The offline process was then closed through its verified `WM_CLOSE`; termination and the ordinary profile/autostart guard passed.

### Current guarded client capture

![Actual ba580 Connect Settings in Daylight and English](r03-public-settings-light.png)

`r03-public-settings-light.png` is a direct screen capture of the owned client intersected with the DWM visible frame: **834 × 773 pixels**, **29,203 bytes**, SHA-256 `9f2daeb4043ae5a440f123e4decfe6097723c69abaad539bdb98e4b836aee554`. Boundary ownership was checked before capture. The image was transferred with length/hash verification and visually inspected; it contains no unrelated desktop pixels. It shows the final candidate after the explicit offline Theme/Language commits.

### Normal background and notification-icon probe

After fresh checks that no Connect process, normal preferences directory or autostart entry existed, the same exact executable was launched with `--background`. Its own normal window was initially hidden. Initialization created an empty normal directory and no settings file. The reviewed watcher may read documented PnP metadata and the existing numeric-loopback cached status endpoint; it does not own a USB command connection.

`Shell_NotifyIconGetRect` for the exact own HWND and icon ID 1 returned success, but its rectangle did not pass the harness's geometry guard. The old harness did not log the rejected raw coordinates. Therefore the cause is not assigned to overflow, DPI, a product defect or an ABI defect. **No physical tray action occurred:** its `Steps` array is empty. Registration/startup evidence is separate from visible-icon, flyout, hide/restore and tray-menu acceptance.

The normal probe was closed by posting `WM_QUIT` only to its exact, reverified UI thread, allowing the application's existing message loop and destructor to finish. Termination was confirmed. This cleanup is **not** described as a successful tray Exit action. Browser/Open Exoboot, auth, setting toggles and console commands were never invoked.

The directory created by this probe was checked to be ordinary and empty after all Connect processes had ended, then removed nonrecursively. No file was deleted. Final snapshots at **04:36:47 UTC** matched the original ordinary Companion settings hash and absent Connect settings/autostart values. No QA-owned process remains.

The next tray harness will retain raw HRESULT/RECT/DPI/window/work-area metadata before any refusal. It may open the standard hidden-icons panel through its verified system UIA button and then locate only the exact Connect icon. It will not change taskbar pinning or settings. That work awaits the separately reviewed R03 build; the old binary will not be relaunched for it.

## Scope and limits

- The unchanged core test binary remains qualified by its actual **498 checks, 0 failures** run. It was not rerun during this follow-up.
- No USB handle, owner command, authentication operation, firmware update, reboot, power action or console write was issued by this QA.
- A bounded normal observer launch is now recorded; it is not proof of real signed readiness, reconnect or device discovery acceptance. No browser/Open action occurred.
- Physical normal tray interaction, notification delivery and actionable WinRT Toasts remain **NOT_RUN**. The current limitation is the icon-geometry guard, not a still-held mouse button.
- No compiler or SDK was installed on Windows. Small test-only interop declarations used the already installed PowerShell/.NET runtime under explicit authorization.
- Short monitor work areas, 200% DPI and complete screen-reader workflows remain outside this executed scope.
- The separately edited R03 product sources require their own gate, binaries and targeted Windows acceptance. These R02 receipts are not reassigned to new hashes.
- The 22 resumed raw receipts/scripts are retained privately in `r03-baseline-ba580-receipts-private.zip`, SHA-256 `6d77dd405d32f334ad86b0807a591ae3298fc5afb67231300aa70bc99197fe68`. Public documentation contains only sanitized facts and the guarded application image.
