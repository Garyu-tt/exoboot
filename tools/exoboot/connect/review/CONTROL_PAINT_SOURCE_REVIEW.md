# Connect native semantic-control painting delta

Source identity: `src/app.cpp`
`0237817a838c2aa90a2273ab8ffd393762a3d94ea71f18214dbbf907051db324`.
The exact patch against the first compiled revision `e57fa411...00ca` is
`control-paint-delta.patch`. This correction changes presentation only.
The shared renderer, tokens, vector data, observer, core reduction, transport,
profile/permission actions and `windows.cpp` are unchanged.

## What changed

- The existing `BS_AUTOCHECKBOX` windows draw a flat toggle track/thumb and
  wrapped label through `NM_CUSTOMDRAW`. Checked, disabled and focus state
  still come from the native control. No paint/focus callback dispatches an
  action and no checkbox is replaced by a nonsemantic hit region.
- Theme/language retain `COMBOBOX`, `CBS_DROPDOWNLIST`, actual strings and
  selection messages. `CBS_OWNERDRAWFIXED | CBS_HASSTRINGS` supplies popup
  item rendering. Their existing subclass paints the collapsed field after
  native paint validation. The arrow is the canonical `EXV_CHEVRON_DOWN`.
- Direct2D uses a cached DC render target and brush from the existing factory.
  The pair is released on theme/DPI reset, failed bind, failed EndDraw and
  destruction. Factory vector geometry is shared unchanged with other draws.
  Bind bounds are physical pixels; paths and toggle geometry use current DIP.
- Text uses the existing native font. Popup strings are bounded before
  `CB_GETLBTEXT`; missing selections remain empty. Checkbox measurement now
  reserves the same track/label space as its painter, retaining narrow-width
  reflow and the prior body viewport.
- High contrast derives palette roles from system colors. Native buttons and
  checkboxes provide their system fallback, and owner-drawn ComboBox rows
  use system selection/text colors. GDI text fallback preserves a readable
  selector when a DC target cannot be created. Native roles, Tab, arrows,
  selection, disabled gates and deferred viewport focus reveal are retained.

## Review and execution boundary

Self-read checked target/brush pairing, HDC acquisition/release, no C++
allocation through the child paint callback, native notification admission,
selection sentinel handling, width/height/DPI conversion and callback absence
from service mutation paths. `git diff --check` passed. Root independently
read the 202-line code delta and reported no source blocker; independent
desktop review is recorded separately before the new R20 gate.

The previous server build and tests EXE do not execute this delta. Fresh
compilation requires a new verified source digest. Live Windows Toggle and
ComboBox providers, collapsed/popup paint, selection keyboard handling,
high contrast and target recreation remain runtime qualifications. Existing
nonblocking compiler warnings are not changed merely for style.
