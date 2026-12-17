# R03 native Windows acceptance — completed checks and remaining scope

The new Connect R03 binary passed the targeted short-window list and native ComboBox checks below at an actual window DPI of **120**. Its owned offline process was then closed, with ordinary settings and autostart unchanged. **Tray interactions and the new Companion Inspector resize check are still pending** because a later read-only preflight found the left mouse button already held. This is a partial qualification, not a claim that all R03 UI behavior passed.

## Exact inputs

| Input | SHA-256 | Size / identity |
|---|---|---|
| Connect executable | `62380bf3ebe7fb4f4741b85cd971d5c9ea2f17a16622b4f9b8ada2acf1f1f502` | 1,470,976 bytes |
| Connect `app.cpp` | `00b9f2345f019c2e4e03daafe2488c71c587c96292b50449afa84f8252058ed4` | R03 source |
| Connect source-review gate | `8b87cc5abe8eba4b382489a220a612cca4e0bea8f045139f7bb00e2fd0177244` | Before server compilation |
| Companion executable | `a5970906c32d54bea02f9023ad9d1034d3aa738e9228ad79d50afa2960740f8e` | 1,815,552 bytes; GUI not launched in this pass |
| Companion `ui.cpp` | `cdb9c9c5629bf930b09451d6c1a0bac9eddbae81dab4f87bf56dad9ccb082216` | R03 source |
| Companion source-review gate | `5071c46fb6ffc363272bbae8c14d90834a62ec1f3506936dcd7ac768196c444b` | Before server compilation |

Both applications have two clean, byte-identical server builds. Connect ran only with `--offline`; no normal R03 Connect process has been started. Companion is prepared to run only with `--offline --offline-profile VisualR03`.

## Observed Connect results

| Case | Result | Actual observation |
|---|---|---|
| Devices at a short client height | PASS | At 300 physical pixels / 240 DIP client height, the body was 48 DIP. The native LISTBOX client and full clip region were both 60 physical pixels. Its actual first row remained visible; native Tab reached Help without invoking it. |
| History at the same height | PASS | The full 60-pixel LISTBOX region and its actual first row were visible. Home/End reached the existing data; Tab reached Clear history without invoking it. |
| Theme ComboBox | PASS | Expanded and focused at 119, 1,106, 2,219 and 3,316 ms. Down then Escape cancelled the draft. A separate Enter committed Daylight; Tab reached Language. |
| Language ComboBox | PASS | Expanded and focused at 110, 1,109, 2,215 and 3,319 ms. Down then Escape restored Russian. A physical click on the observed English item committed it; Tab reached Home. |
| Caption accessibility | PASS | Real native Button names were semantic in Russian and English. |
| Owned offline cleanup | PASS | Exact-process `WM_CLOSE` completed. Ordinary Companion/Connect settings and both autostart values were unchanged. No global input was sent during cleanup. |
| Tray, flyout, keyboard menu anchor, Exit | NOT RUN | Fresh input guard blocked the normal R03 phase before launch. |

The actual Devices and History lists each contained **one row**. No synthetic device or history data was inserted. These results qualify the previously clipped native list area and reachability of actions; they do not claim a multirow scrolling test.

### Harness admission failures retained

The first short-list helper refused input because its initial owned keyboard-focus seed was absent. It did not resize or send Tab. The second helper completed the Devices case, then rejected a physical History navigation point because its topmost-control guard did not match; it restored the original bounds. A separate targeted History helper used explicit native UIA navigation and passed the list and native keyboard checks. These receipts are retained as `INCOMPLETE`, `INCOMPLETE` and `PASS`, respectively. No product failure was inferred from the admission refusals.

## Input boundary and pending work

At 05:01:47 UTC on 17 December 2026, a read-only check returned `GetAsyncKeyState(VK_LBUTTON) = -32768`: high bit set, low bit clear. The owned Connect process was already gone and no Connect process was running. Foreground-thread `GetGUIThreadInfo` succeeded with capture HWND zero; the reported last input was approximately 31 ms old. The cause was not established.

The last actual mouse action in the successful helper had been the English item click. Its `finally` path released the button, and the completed regression receipt explicitly recorded `LeftButtonReleased=true`. The later screenshot used activation and screen copying, without mouse input. No unknown mouse-up, forced release, taskbar setting change or owner-window interaction was attempted.

Pending qualification is bounded to the new Connect tray workflow and Companion Inspector focus/visibility across its narrow/short resize case. The prepared harnesses may resume after a naturally clear input preflight; their preparation and source review are not runtime acceptance.

## Screenshot

![Actual R03 Connect Settings in Daylight](connect-r03-settings-daylight.png)

The image is a direct capture of the current verified R03 window, cropped by its client/DWM/work-area bounds, with safe edge insets. It is **834 × 773**, 29,203 bytes, SHA-256 `9f2daeb4043ae5a440f123e4decfe6097723c69abaad539bdb98e4b836aee554`. The unchanged Settings pixels happen to match the older build's capture; this image was captured again from the new R03 process.

## Test and release boundaries

Connect's core test executable is byte-identical to the version already executed on Windows: SHA-256 `a378b709800d3ce25efddf1d404e60c05ba017244804496009949693b2c77008`, **498 checks, zero failures**. It was not rerun and is not represented as a new execution. No physical console, USB handle, owner command, authentication, firmware write, browser/Open Exoboot action, notification simulation or global DPI change was part of this pass.

The earlier `ba580…` R02 follow-up remains separately documented under `tools/exoboot/connect/review/windows-r02`. Raw process identities, local user paths and profile hashes remain in private evidence outside the publication tree. The paired machine's ordinary profile and autostart state were preserved.
