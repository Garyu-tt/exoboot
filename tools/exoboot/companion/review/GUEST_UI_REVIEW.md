# Guest-mode UI: independent focused source review

Date: 2026-12-17. Reviewer: desktop-services agent, independently of the native
UI author. Read the frozen `src/ui.cpp` and `include/companion/ui_model.hpp`
delta against HEAD, plus surrounding dispatch, snapshot, navigation, layout,
and theme code. No compiler, runtime test, or physical-device operation was run.

## Decision and evidence

No new source blocker was found within this UI scope.

- Control 2106 is a native, tab-accessible `BS_AUTOCHECKBOX` with RU/EN labels.
  `BM_SETCHECK` follows the service snapshot's `guest_mode`; both the layout and
  click handler reject changes while busy or `guest_transition` is active.
  It dispatches only `SetGuestMode` with `0` or `1`. The UI does not load or save
  credentials itself. The new state fields participate in default comparison,
  so snapshot refresh observes access-mode changes.
- Owner-key import/delete are disabled in guest and transition states, with
  handler checks before their file/confirmation dialogs. IPMI controls and
  their handler use the same restriction; WebView visibility also requires
  neither guest nor transition. Autostart and reconnect toggles have both
  disabled-control and handler guards. Offline autostart/key guards remain.
  The existing WM_COMMAND boundary accepts only the owned, visible, enabled
  HWND. Slot queries are explicitly unavailable for guest access.
- Transition state disables ordinary idle operations and refresh shortcuts,
  supplies an explicit connection label, and hides the embedded panel. These
  UI controls do not replace the service's dispatch/execution authorization;
  that layer receives a separate independent review.
- `console_theme_applied()` rejects transition state. Entering or leaving that
  state triggers `apply_theme()`, alongside the existing epoch, connection,
  palette, and offline invalidation. The same-session, nonzero-epoch and valid
  RGB requirements remain intact; no theme synchronization is fabricated.
- Navigation tables, page IDs and their constexpr contract are unchanged:
  four root folders, then Back plus 3/3/4/2 children, at most five per level.
- Connection layout provides separate DIP ranges: USB card 160..462; checkbox
  350..386; explanatory text 395..449; Wi-Fi card 488..690. Wi-Fi controls move
  down by 102 DIP. Content extent is updated to `712 - 148`, while controls and
  drawing retain the same scroll offset. These nominal boxes do not overlap.
  Pixel rendering, keyboard scrolling and localized wrapping remain R22 checks.
- Final RU/EN wording describes available status without owner keys and says
  changing autostart is unavailable. It does not promise that an existing
  Windows Run entry is deleted. Protocol details are kept out of this UI note.

## Frozen fingerprints

| File | SHA-256 |
| --- | --- |
| `src/ui.cpp` | `e5b8bbff5978e3ebc7719e4b0b7616f63e7331c015c15757bc454e5141cceb18` |
| `include/companion/ui_model.hpp` | `46a3a71410ea6ea55f61826d216e49b27f7168f66b5943e623ad048ac682d945` |

This report approves the reviewed source delta for the aggregate review gate;
it does not claim Windows acceptance or prove service/backend access policy.
