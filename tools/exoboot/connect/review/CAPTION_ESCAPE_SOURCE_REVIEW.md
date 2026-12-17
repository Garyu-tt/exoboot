# Connect attempt03 — caption names and native dropdown Escape

The exact attempt02 Windows binary exposed the caption glyphs, rather than the
localized action names, through both UI Automation and GetWindowTextW. The
original IAccPropServices names did not reach the native Button UIA provider.
It also consumed Escape before an open native ComboBox could cancel its list.
Both findings came from bounded offline execution; the observer and device
interfaces were not used.

The scoped correction keeps semantic localized text on each caption HWND,
paints the same symbol separately by its existing ID, and refreshes names on
localization, resize/maximize and tray recreation. Caption-only high-contrast
painting uses the existing system-color palette. Other native controls keep
their previous high-contrast path. The open known ComboBox now receives its
original Escape key exactly once before application shortcuts; a closed list
retains the existing application-close behavior.

Root inspected the complete delta and neighboring creation, native command,
focus, painting, close and resize paths. An independent review found the missing
tray-recreation name refresh; it was added before compilation. The final
independent report also covers the open-dropdown Escape guard. No owner,
transport, state reducer, URL admission, preference or device action changed.

Reviewed app.cpp SHA-256:
`9f7484617d04bd1512ccdc07135094036e6981f802c45256418a326ed9ee910d`.

Disposition: source PASS, authorized for a fresh isolated server build after
the complete 22-input gate and review hashes are verified. Actual Windows UIA
names, both dropdown Escape paths, Tab traversal, normal caption painting and
Maximize/Restore remain to be checked on the new executable. This source record
does not predeclare those results. Original attempt02 receipts are retained.
