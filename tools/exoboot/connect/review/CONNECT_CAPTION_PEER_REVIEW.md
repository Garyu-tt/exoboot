# Connect caption accessibility and dropdown Escape — independent source review

Date: 2026-12-17. Disposition: **PASS for the scoped source delta after the
tray-recreation name refresh and open-dropdown Escape guard were added.** This is a source review, not a claim
that the replacement executable has already passed Windows acceptance.

## Reviewed inputs

| Input | SHA-256 |
|---|---|
| `src/app.cpp` | `9f7484617d04bd1512ccdc07135094036e6981f802c45256418a326ed9ee910d` |
| `review/caption-accessibility-delta.patch` | `07690c15c35268afdd91ff7dfc9df77f551f2c4c98cb24ab68e1ea0705abc743` |

The review compared the complete attempt02 → attempt03 patch and the adjoining
control creation, localization, theme palette, custom-draw admission, tray,
resize and close handlers. Application source was read only; no source edits,
compiler invocation, Windows action or device operation were performed by this
reviewer.

## Findings and closure

The first candidate (`ec0da485…`) updated semantic caption names during ordinary
text refresh and `WM_SIZE`, but not after `TaskbarCreated` rebuilt the tray icon.
If re-registration failed, the close action's old accessible name could still
say “Hide to tray” while the existing close handler would terminate Connect.

The author added `caption_names()` after `add_tray()` / `update_tray()` in that
existing event branch. The interim caption-only source
`3fc6a846de839a9d96cb5a282afa68ba8836fdfedbc37915a050f3a4cf2ff17d`
received a source PASS. The finding remains closed in the final source above.

Desktop acceptance then found that the application's global Escape shortcut
closed the window while a native combo list was open. The additional `run()`
guard was read independently: it requires one of the two known combo HWNDs,
focus on that combo or its child, and a true `CB_GETDROPPEDSTATE` result. Only
then is the original key message translated/dispatched to the native control,
followed by `continue`; application close and dialog translation cannot consume
that same key again. For a closed combo, the original Escape-to-close path is
retained. It neither edits selection nor creates a new command/provider path.
No blocker was found in this added delta; target execution remains required.

## Source checks

- Real `BUTTON` HWND text now contains the localized Minimize, Maximize/Restore
  and Close/Hide-to-tray action names. The obsolete caption MSAA property
  overrides were removed, avoiding two competing caption-name sources.
- Painting selects the familiar caption symbol by the existing control ID.
  Non-caption text continues to come from `GetWindowTextW`; caption painting
  replaces no navigation, command ID, click admission or native window action.
- Name refresh runs after controls and tray initialization, during localized
  `update_text()`, after non-minimized `WM_SIZE`, and after tray re-registration.
  The early control-existence guard makes pre-control resize messages benign.
  Maximize/Restore uses the current `IsZoomed` result, including native resize
  transitions outside the caption button's own command handler.
- The high-contrast exception is confined to the three caption controls so
  semantic HWND text is not painted as a long label into a symbol-sized button.
  The existing high-contrast palette supplies system window/text/disabled-text
  colors; other pushbuttons keep their native high-contrast drawing path.
- `NM_CUSTOMDRAW` still accepts only known controls whose actual HWND matches
  the registry. Drawing remains limited to the prepaint stage and preserves
  the existing focus indication and GDI object cleanup.
- The `WM_CLOSE` action, tray ownership, observer state, URL admission,
  network/USB boundaries, preferences and backend contracts are unchanged.
  The only keyboard admission change gives an open native combo the first
  Escape instead of invoking that unchanged application-close action.

## Remaining acceptance boundary

The next reviewed build must be checked on Windows for actual UIA names and
unchanged visible symbols in both languages, including Maximize → Restore name
changes. Both Theme and Language dropdowns need a physical Escape check that
confirms list cancellation while the window remains alive. High-contrast
rendering and taskbar-restart behavior were inspected in
source only; no OS setting or Explorer process was changed for this review.
This report does not substitute for that runtime evidence or for the refreshed
R20 input digest.
