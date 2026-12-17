# Exoboot Connect R02 — Windows qualification record

Recorded on 2026-12-17. This is a cumulative, bounded Windows check, with every result tied to the binary that was actually executed. **The final attempt05 binary passed transfer verification and offline startup. Its final physical ComboBox regression and normal tray check are NOT_RUN_INPUT_PREHELD_GUARD because a pre-held mouse button prevented safe input. The owned process was then closed and ordinary profile/autostart preservation passed. This is a test-environment block, not an observed failure of the final application.**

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

A further meaningful test exposed a different defect: after one physical arrow click, the popup was expanded at 128 and 514 ms, then collapsed at 1,610 and 2,812 ms. Focus and foreground remained in the owned application throughout; no keyboard input was sent, and the button was released. Source inspection connected this to periodic observer presentation updates. The final candidate contains the reviewed fix that defers ComboBox presentation while an open-list transaction is active and distinguishes commit from cancellation. **Source closure is not claimed as runtime closure.**

The attempt03 process was closed through its verified Close control. Ordinary profile and autostart state remained unchanged. Historical safe captures from attempt02 are retained separately and are not labeled as final-candidate screenshots.

## Final attempt05: what was actually observed

The transferred archive and its sole executable were verified against exact length, SHA-256 and an allowlist before launch. The executable started with `--offline`, exposed the expected offline window class, and was responding. The initial in-memory choices were Obsidian and Russian; caption controls exposed native Button/Invoke semantics. These are startup observations, not completion of the pending physical tests.

The prepared regression stopped before its first physical click or key. Its raw receipt records an empty `Steps` array and `Owned point or preheld button guard refused click`. An independent read-only check at **03:59:19 UTC** obtained signed `GetAsyncKeyState(VK_LBUTTON) = -32768`: the high bit was set and the low bit was clear. This was a currently held button, not merely the API's low-bit “pressed since last call” indication. `GetGUIThreadInfo` for the owned application thread showed mouse capture owned by the application, no move/size flag, and no foreign capture. That check sent no input and did not activate any window.

No compensating mouse-up was injected. Both ComboBoxes staying open through more than three seconds of observer updates, changed-selection Escape cancellation, explicit Enter/item-click commit, and subsequent Tab/caption behavior remain unexecuted. Normal tray registration, hide, restore, flyout and Exit also remain unexecuted. Both scopes are recorded as `NOT_RUN_INPUT_PREHELD_GUARD`; neither is counted as a passing GUI test.

### Final cleanup and profile guard: PASS

The final bounded read-only check at **04:10:37 UTC** still returned signed `VK_LBUTTON = -32768`, with high bit set and low bit clear. The exact application hash, executable path, process start time, `--offline` command line, window class and owning process were verified before posting **one `WM_CLOSE` only to the owned offline window**. `WaitForExit(5000)` confirmed process termination. No global input, mouse-up or window activation was sent. An application exit code was not available from the process wrapper and is not asserted as zero.

Before/after snapshots matched, and matched the preserved historical guard: ordinary Companion settings retained the same SHA-256, the normal Connect directory and settings file remained absent, and both applications' autostart registry values remained absent. No profile content was restored or overwritten. The final candidate has no remaining QA-owned process, and no normal-mode Connect launch occurred.

A direct final-candidate screenshot attempt refused capture because its boundary was occluded. No final screenshot is included in this record, and no historical screenshot has been substituted for one.

## Scope and limits

- No USB handle, owner command, authentication operation, firmware update, reboot, power action or console write was issued by this QA.
- No browser/Open action or normal-mode application launch has occurred in this record. The offline GUI does not poll a gateway or perform PnP discovery.
- No compiler or SDK was installed on Windows. Small test-only interop declarations used the already installed PowerShell/.NET runtime under explicit authorization.
- Native taskbar notifications, actionable WinRT Toasts, reconnect, real Ready status and a signed hardware session are not qualified by these tests.
- Native ComboBox behavior in the final candidate is still pending physical regression; accessibility was observed through the standard Windows native control providers, not a replacement provider.
- Raw private receipts preserve unsuccessful attempts and exact process/transfer identity. Public documentation contains only the relevant sanitized facts.
