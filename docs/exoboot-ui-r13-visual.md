# Obsidian R13 - visual hierarchy

Baseline R12 37ba4695. Restore opaque blue-black action surfaces,
subtle full borders and 3px corners in the shared row style.
Sidebar keeps its own transparent inactive rows, separate pressed
style, and a selected surface with a 4px accent stripe and accent
label. Group headings use the theme accent. Navigation selection is
updated both at creation and on the existing tab-load callback.
Add noninteractive header chrome, page separators and rail edge;
use existing InterUI 30px heading font and 20px body typography.
Custom palette overrides remain supported. Native action buttons
retain their original single label and click callbacks, including
toggle and choice contracts. Existing row geometry is retained.

Acceptance: 34 route tests, 15 geometry/visual/lifecycle tests,
6 MEAPI Python tests. ARM Nyx 538533 bytes (+976 vs R12).
SHA256 bf99d9ffb9072ec9327a3cc3f98f75a5d9653a3d1f96527992de65797ad71e34.
Existing unused-function and linker RWX warnings remain.
Tests are source-level, contrast arithmetic and mocked lifecycle,
not LVGL framebuffer or physical controller acceptance. The physical
appearance of custom palettes, actual font fit and long labels still
need checking. No firmware activation or device writes performed.
Next: hardware acceptance via existing authorized update workflow,
with rollback image retained and actual screenshots, not mockups.
