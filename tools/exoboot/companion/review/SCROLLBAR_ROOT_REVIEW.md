# Focused native scrollbar source review

2026-12-17. Root independently inspected the complete `src/ui.cpp` diff against
Companion implementation commit `9ef39b75917049da192ef749a89d925ec2980641`.
Reviewed source SHA-256:
`9eea28ffb045dc57d16f04b0345da5fa535b650b4c00f632783993554bd024b5`.

The original Windows screenshot and UIA receipt identify an application-owned
white top-level non-client scrollbar in the dark custom interface. This is a
concrete visual defect, not a proposed redesign. The correction removes only
the top-level `WS_VSCROLL`/`SetScrollInfo` and draws a palette-aware D2D thumb
inside the existing right padding, bounded by the content header and footer.
Native text/list/combo editing and its accessibility remain intact. No new
dependency, firmware operation, provider state or transport code is introduced.

## Independent findings

- Track geometry cannot overlap the functional controls or WebView content:
  both use the existing `content_width()` right margin. The thumb ratio is
  bounded and avoids division by zero when no scroll range exists.
- Wheel, page clicks, thumb movement, keyboard focus revelation and ordinary
  line/page messages share `set_scroll()`. Logical scrolling and the canonical
  current view remain coherent; layout now persists the clamped resize result.
- Mouse coordinates use signed Win32 extraction and logical DPI scaling.
  Resizing, DPI changes, navigation and asynchronous content-size changes retire
  the old drag geometry. No captured pointer is reused across such a transition.
- Capture ownership is checked before release. State is cleared before
  `ReleaseCapture()` can synchronously send `WM_CAPTURECHANGED`. Capture loss,
  cancellation, Escape, deactivation, hiding and destruction finish the drag.
- PageUp/PageDown/Home/End do not intercept edit, combo, list, slider or embedded
  browser input. Ctrl/Alt combinations retain their original behavior.
- Drawing uses the current palette and high-contrast colors. The thumb occupies
  only the right functional viewport; left and middle navigation stay fixed.

No source blocker was found. The separate peer review and fresh aggregate R20
digest must be recorded before compilation. This source review is not a runtime
claim: the corrected EXE still requires scoped actual Windows interaction and
visual checks. The original six native test executables can retain their earlier
execution receipts only if the new build proves their bytes are unchanged.

The custom D2D scrollbar does not add its own UI Automation ScrollPattern.
Native child-control accessibility, Tab/F6 navigation and focus-driven scrolling
are preserved. A programmatic ScrollPattern result from the earlier OS scrollbar
must not be represented as a test of this replacement.
