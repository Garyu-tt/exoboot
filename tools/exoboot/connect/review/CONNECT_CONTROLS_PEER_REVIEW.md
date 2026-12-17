# Connect R02 semantic-control paint peer review

Reviewer: desktop_services, independent of this scoped change by native_ui.
Source-only PASS for the reviewed delta; no compilation or Windows execution
was performed by this review.

Reviewed `tools/exoboot/connect/review/control-paint-delta.patch` in full against
the previous `e57fa411` viewport revision. Current `src/app.cpp` SHA-256:
`0237817a838c2aa90a2273ab8ffd393762a3d94ea71f18214dbbf907051db324`.

The checkbox remains a native `BS_AUTOCHECKBOX`; checked/disabled/focus state is
read from the existing control and custom-draw dispatch verifies the exact HWND.
The combo retains `CBS_DROPDOWNLIST`, `CBS_HASSTRINGS`, original selections and
native popup/keyboard/UIA behavior. Painting adds no action or value dispatch.
The popup uses bounded native item strings; its height is still excluded from
the body viewport's scroll extent and focus reveal.

The shared D2D painter is used for the actual vector chevron. The DC target and
its brush are discarded together on creation, binding or EndDraw failure, theme
change and destruction. Every successful BeginDraw reaches EndDraw; GDI font/DC
state and temporary brushes are restored/released. Native checkbox fallback and
system-colored owner-draw combo items cover high contrast; failed D2D drawing
retains readable text. Shared geometry remains device independent.

No remaining blocker found in this delta. Observer/transport/auth/profile code
and test inputs are unchanged. Actual Windows screenshots, popup selection,
keyboard focus, short-viewport clipping and DPI behavior remain required runtime
checks on the new reviewed binary, not on the superseded first-pass executable.
