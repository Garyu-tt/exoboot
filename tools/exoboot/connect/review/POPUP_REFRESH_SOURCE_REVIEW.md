# Connect native list stability — scoped source review

Actual attempt03 Windows execution reproduced an open Theme list collapsing
after 1.6 seconds without another tool call, keyboard input or foreground/focus
change. The observer posts results every two seconds even in offline mode. Its
unchanged receive path updates the model, then the former presentation rebound
ComboBox selection and geometry unconditionally, cancelling the native list.

The correction preserves both native dropdown transactions until a posted
close flush. While a transaction is active, only HWND text/font/layout rebinding
is deferred; authoritative observations, reducer state, Open revalidation,
history and tray updates continue. The early return precedes syncing_=true.
Both ordinary polling and phase-change refresh use this guarded presentation.

Open-list preference changes are committed only after native SELENDOK and
actual list closure. SELENDCANCEL discards the draft. Transaction state survives
CLOSEUP until the posted flush, so a late SELCHANGE cannot save a cancelled
draft. Theme indices 0..2 and language indices 0..1 are validated before commit;
closed-combo keyboard changes retain their existing behavior. Theme/font updates
therefore cannot interrupt browsing an open list. Real resize/page changes
retain their existing handling.

The root read the complete delta and adjoining native message, render, settings
and receive paths. No observer, USB/network, state-reducer, endpoint/Open,
firmware, permission or persistence implementation was changed. Only the UI's
commit timing and rebinding during native list interaction changed.

Reviewed source: app.cpp SHA-256
`f8ff8ee52e3f026f67bbae10dfe814e72a567ed38a5f7a66b81eb274263cc915`.
Source review PASS is subject to the accompanying independent review and a
fresh R20 gate before build. Windows acceptance must keep both lists open through
an observation cycle, then check cancellation, explicit commit, Tab and cleanup.

Primary notification contracts, read during this correction:

- https://learn.microsoft.com/en-us/windows/win32/controls/cbn-closeup
- https://learn.microsoft.com/en-us/windows/win32/controls/cbn-selendok
- https://learn.microsoft.com/en-us/windows/win32/controls/cbn-selendcancel

The documented order of CLOSEUP and SELCHANGE is not fixed; this is why the
transaction is not cleared synchronously in the CLOSEUP handler. The source
record does not predeclare a new build or Windows pass.
