# Custom scrollbar — independent source review

Date: 2026-12-17. Reviewer: firmware-contracts agent, independently of the UI
author and root reviewer. **Disposition: PASS; no source blocker found in this
scoped delta.** The reviewed content may proceed to the parent's refreshed
review gate and build. GUI acceptance remains pending for the resulting binary.

## Reviewed identity and scope

- Base commit: `9ef39b75917049da192ef749a89d925ec2980641`.
- Frozen `src/ui.cpp` SHA-256:
  `9eea28ffb045dc57d16f04b0345da5fa535b650b4c00f632783993554bd024b5`.
- Read as interface context, unchanged `include/companion/ui.hpp` SHA-256:
  `177ef2ffe396a7423f22660dc93374ff8ef93eb55f496e11a6002e0b5e7424f6`.
- Source diff: one file, 115 insertions and 12 deletions. `git diff --check`
  passed. The author confirmed the patch was frozen before the final reread.

The change removes the main window's OS non-client vertical scrollbar and its
SetScrollInfo/GetScrollInfo path, then draws and handles a bounded Direct2D lane
inside the existing detail-column right padding. Native child controls retain
their own scroll behavior. No service, firmware, provider or transport change is
part of this review.

## Checked behavior

**Geometry and drawing.** A common `max_scroll()` supplies clamping, thumb ratio
and drag mapping. A zero/small range returns an empty track before division;
nonpositive track/content dimensions return an empty thumb. Thumb height and
travel remain bounded. At the actual layout padding choices (16 and 24 logical
pixels), the hit lane begins to the right of the padded form edge. The WebView's
explicit rectangle ends inside that form edge. Track height excludes header and
footer. Drawing occurs after the content translation and clip are restored, so
the lane stays fixed while only the detail content moves.

**DPI, resize and asynchronous layout.** Pointer coordinates use signed
GET_X_LPARAM/GET_Y_LPARAM and are converted by the current DPI scale. A pointer
outside the window while captured clamps to a valid scroll extent. Resize and
WM_DPICHANGED retire an existing drag before updating geometry. Layout also
retires it if the content/viewport extent changes, or the scroll range vanishes,
preventing a stale grab offset from controlling a newly sized thumb.

**Capture lifetime and reentrancy.** Thumb press records a grab offset and marks
dragging only if GetCapture confirms this window owns capture. Drag motion
requires both the same capture owner and the left button still held. The common
finish helper clears dragging/hot/offset state before ReleaseCapture, so the
synchronous WM_CAPTURECHANGED notification cannot repeat cleanup. It releases
capture only when this drag owned it; it never releases another control's
capture. Mouse-up, lost capture, cancel mode, deactivation, hide, destruction,
route restoration, wheel input and Escape all retire the relevant gesture.

**Hover and controls.** Parent hover state is separate from the existing native
button hover map. Track hit testing is half-open and requires positive geometry.
Mouse-leave and drag retirement invalidate the painted state. The existing child
hover subclass remains intact; no child HWND is added over a native editor or
WebView. A track click focuses the main window/detail region and pages once;
it does not invoke a content action.

**Keyboard ownership.** PageUp/PageDown/Home/End act only when the main window
or a known non-editor control has focus, and Ctrl/Alt are not held. Edit, Combo,
List and Slider controls keep these keys. A combo's nested edit or a WebView
child fails the exact HWND-to-Control match and is not treated as a page control.
Escape consumes only an active scrollbar drag. Existing F6/Tab and focus-to-view
scrolling are preserved. WM_VSCROLL keeps line/page/top/bottom requests while
rejecting child-origin notifications; it no longer invents a native thumb state.

**Canonical scroll/history.** All new motion uses the existing `set_scroll` path,
which clamps, stores the current shared view's scroll position, lays out controls
and notifies WebView geometry. Layout now also records a clamped position after
resize/content change. Route entry restores the saved view and stops the old
drag; section/back paths retain their existing save/restore calls. There is no
second scroll history or alternate action dispatch.

## Verification boundary

This was read-only source review. No compiler, test executable, window input,
physical device operation or source edit was performed. Only this review file
was written. The prior `c2cf77a…` binary cannot establish runtime acceptance of
the new lane.

The corrected build still needs actual thumb/track/wheel/key interaction,
capture-loss/resize behavior, theme appearance and route restoration checked on
its own HWND. The D2D lane is not a separate native SCROLLBAR control; this source
review does not claim UIA ScrollPattern equivalence or a screen-reader result.
Keyboard/wheel access is explicitly retained in the implementation. Root owns
the renewed gate/build identity and desktop QA owns the runtime receipts.
