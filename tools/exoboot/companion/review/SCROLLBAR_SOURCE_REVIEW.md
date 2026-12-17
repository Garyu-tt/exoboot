# Themed detail scrollbar — implementation and source review

Status: saved and frozen for scoped independent review before a new build. This record does not claim that the changed scrollbar has been compiled or exercised on Windows.

## Observed defect and scope

The real Windows screenshot `review/windows/shared-initial-ru.png` shows a bright native scrollbar spanning the entire right edge of the dark three-column window. The main window carried `WS_VSCROLL`, and layout updated its non-client scrollbar through `SetScrollInfo(..., SB_VERT, ...)`. This visually crossed the custom title/status areas instead of belonging to the detail form.

Executable source changed only in `src/ui.cpp`, SHA-256 `9eea28ffb045dc57d16f04b0345da5fa535b650b4c00f632783993554bd024b5`. The actual public header is `include/companion/ui.hpp`; it is unchanged, SHA-256 `177ef2ffe396a7423f22660dc93374ff8ef93eb55f496e11a6002e0b5e7424f6`. No service, protocol, dependency or build change is required.

## Implementation

- Removed the main `WS_VSCROLL` and native `SetScrollInfo`/`GetScrollInfo` path. Existing scrollable native fields and lists keep their own controls and input behavior.
- Added a Direct2D rail and proportional thumb drawn with the existing target/brush and palette. High contrast uses the current system-derived palette. There is no new device resource lifetime.
- The hit lane fits entirely in the pre-existing right padding: 14 DIP in ordinary layout, 12 DIP in compact layout. It starts four DIP below `kContentTop` and ends four DIP above the footer. Native controls and the embedded WebView occupy the existing `content_width()` rectangle and do not overlap it.
- Thumb size reflects the viewport/content ratio with a 32-DIP minimum bounded by track height. The bar disappears when the detail range is effectively zero. Thumb position and drag use the full floating-point scroll range, without a 16-bit scrollbar message position.
- Dragging, track page clicks, wheel, standard line/page requests, page keys and existing focus/gamepad navigation use the same `set_scroll()` function. Layout clamps the position and records the actual clamped value in the shared route view.
- Mouse capture is released on button release, Escape, cancellation, deactivation, capture loss, hiding, destruction, resize, DPI change and route restoration. An asynchronous change in form height also retires the old grab geometry. State is cleared before `ReleaseCapture`, and capture is released only when this drag owns it.
- `GET_X_LPARAM` / `GET_Y_LPARAM` preserve signed mouse coordinates, which are converted to DIP using the current scale. Dragging outside the client area clamps to the valid range.
- Added Page Up/Down and Home/End for the host or owned buttons. Edit controls, dropdowns, lists, sliders and WebView2 retain their native key handling. Existing Tab/F6 paths and native control accessibility remain; this change does not add a separate custom UI Automation scrollbar provider.

## Source checks

Read the complete delta, range geometry, control/WebView bounds, route memory, keyboard routing, capture teardown and existing Direct2D paint/resource paths. `git diff --check` completed without errors. The parent independently inspected the same frozen snapshot and reported no source blocker. A separate focused peer review is recorded in `SCROLLBAR_PEER_REVIEW.md` when completed.

Primary Win32 references used for the input boundary:

- [WM_MOUSEMOVE](https://learn.microsoft.com/en-us/windows/win32/inputdev/wm-mousemove) — signed coordinate extraction with the Windowsx macros.
- [SetCapture](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setcapture) — capture ownership and release.
- [WM_CAPTURECHANGED](https://learn.microsoft.com/en-us/windows/win32/inputdev/wm-capturechanged) — notification also occurs for an application's own release.

No compiler, EXE, USB action or physical-console operation was run by this implementation pass. Focused Windows acceptance still needs actual thumb dragging, track clicks, wheel and page keys; stationary navigation/header/footer; final-control reachability through Tab; resize/DPI/capture-loss behavior; and light/dark rendering. Broader unrelated tests are not implied by this source record.
