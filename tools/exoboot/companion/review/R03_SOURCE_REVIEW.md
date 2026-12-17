# R03 native desktop UX — author source review

Scope: the three root-approved presentation corrections in the isolated
`exoboot-visual-r03` worktree. Its local materialized HEAD is
`61cdaf304fe96a9fdcc3fba6a6a5be02b12ff19b`; its tree is the exact published
PR277 tree `f02bb8a61d99320a084a8dba1ee5c11a489d2be9` from remote commit
`aaa0acc8e060c3acb1d8448ba2ee458674650e17`.

Exact before/after fingerprints and patch digest are in `source-delta.json`.
`native-ux-fixes.patch` contains the complete two-file source delta. This is an
author source review, not a new R20 gate, build result or Windows acceptance.

## Connect native list height

The Devices and History list HWND heights are capped at the actual functional
viewport. The viewport cap is rounded down to a physical-pixel boundary before
conversion back to DIP, so rounding cannot enlarge a list beyond the available
height. Existing preferred heights remain unchanged when they fit. The original
native LISTBOX classes, keyboard handling, contents and external action scrolling
remain in use.

Previously, a 240-DIP client left a 48-DIP body, but History retained a 120-DIP
HWND. Focusing it aligned the lower edge and clipped the first 72 DIP without
changing the list's own client area. Now its HWND is at most 48 DIP, so the existing
focus-reveal operation can place the complete list within the body and the native
control owns scrolling its rows.

At zero or less than one DIP of usable list height, the list is not placed. The
normal layout visibility pass hides it and the normal dialog Tab order excludes
the hidden HWND. This avoids a manufactured oversized list. Other fixed chrome
and actions keep their existing layout. A viewport smaller than one text row
cannot display a complete row; this patch makes no claim otherwise and does not
change the owner's display settings. Growing the window places the list again.

## Companion focus after resize/DPI

Both resize paths capture only a currently registered, placed, available,
visible and enabled focused control before changing geometry. After layout they
revalidate the exact HWND/ID and placement/availability, and reveal that same
functional control through the existing `focus_control()` path.

No button click, parameter submission, route activation or service dispatch is
introduced. The original six-DIP focus inset remains the default for all other
callers. Only resize restoration reduces that inset when necessary to fit the
same control in a very small viewport.

The helper does nothing for absent/replaced/unplaced/disabled controls, a hidden
or minimized app, an app that is no longer foreground, fixed navigation/chrome,
shade controls, a detail obscured by the shade, or a non-Inspector detail while
the Inspector is active. A control hidden only by the new scroll geometry is
eligible for restoration; a control that was already hidden before resize is
not captured. If the actual viewport is smaller than the control itself, no
impossible focus restoration is attempted. WebView-owned focus is not a
registered Companion control and is left to WebView.

`WM_DPICHANGED` can synchronously cause `WM_SIZE`; each pass revalidates its own
captured HWND. Repeated restoration only adjusts scroll/focus and does not
activate the selected function. The existing target recreation, DPI/font
handling and shared-route scroll storage remain unchanged.

## Connect tray menu position

The menu obtains the rectangle of its own registered tray icon using the exact
main HWND and icon ID 1. A successful, nonempty rectangle anchors the menu at the
icon's lower-left edge. Signed screen coordinates are retained for secondary
monitors. If normal tray registration is unavailable, the icon lookup fails, or
the rectangle is empty, the existing cursor-position behavior is used instead.
No tray icon is created by this helper; offline mode remains without a tray.

This avoids interpreting undocumented coordinates from `WM_CONTEXTMENU` under
`NOTIFYICON_VERSION_4`, and avoids placing a keyboard-invoked tray menu at an
unrelated mouse position. The native menu, labels, enabled gates, foreground
handoff, WM_NULL close workaround and explicit actions are unchanged.

## Performed checks and remaining validation

Performed: reread the complete two-file delta and adjoining layout/focus/message
paths; `git diff --check` passed; recorded exact source hashes; verified all
existing R20/freeze files remain byte-identical to the baseline. No compiler,
test suite, executable, GUI input or hardware operation ran. Delivered R02
trees and archives were not modified. Existing R20 files do not authorize a
build of this changed source; parent review and a fresh gate remain required.

Targeted Windows checks after that gate/build:

1. Connect Devices and History at a body height below their previous 80/120-DIP
   minima: Tab into the list, verify its first/current row is visible, and use
   native row navigation plus external actions. Restore normal size. An
   artificially tiny/zero body may hide the list, without a negative rectangle
   or exception. Do not change global display settings to perform this check.
2. Companion: focus Inspector Open at a wide size, reduce to a narrow supported
   size, and verify the same control and focus indicator are revealed. Resize
   alone must not dispatch Open; one explicit Enter must dispatch once. Check a
   disabled/absent detail and background/minimized window do not acquire focus.
   A per-window DPI transition should retain the same rules without changing
   global font or DPI settings.
3. Normal Connect tray: with the mouse elsewhere, invoke the menu through the
   keyboard and verify it is next to the icon; Escape cancels and the existing
   explicit Open Connect/Exit paths remain native. Failed tray lookup must keep
   cursor fallback. This is separate from the already scoped ComboBox regression.

## Primary contracts

- https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setwindowrgn
- https://learn.microsoft.com/en-us/windows/win32/api/shellapi/nf-shellapi-shell_notifyicongetrect
- https://learn.microsoft.com/en-us/windows/win32/api/shellapi/ns-shellapi-notifyicondataw

