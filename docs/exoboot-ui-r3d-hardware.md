# UI R3d - remaining hardware diagnostic detail pages

Baseline R3c d0f4aad7. SoC/DRAM, internal eMMC and microSD diagnostic
pages now use the split detail viewport with the permanent sidebar.
Existing data acquisition, export, benchmark and warning callbacks are
unchanged. Shared diagnostic sections have measured heights and a
320/620 label/value layout within the 980px content budget. Sections
stack vertically, with automatic scrollbar and header Up/Down actions.
The wafer graphic and version label are now children of the detail
content rather than screen overlays. Existing wafer close cleanup is
retained. The SD benchmark error-label reference is cleared on close,
including sidebar navigation. The eMMC partition table retains the
existing bounded entry count for buffer safety; the truncation message
now accurately describes the diagnostic limit rather than screen size.
Header labels shortened to preserve room for controls.

Acceptance: 26 route tests, 10 visual/geometry/boot logo tests,
6 Python MEAPI admin tests, ARM Nyx 529941 bytes (+1064).
These are source-level checks and a real compile, not a physical
LVGL rendering or controller acceptance. Existing linker RWX warning
remains. No device update, new hardware access, or storage operation.
Remaining work: partition editors, specialist setup dialogs, emuMMC
change/create and operation-progress windows; actual device visual
and input validation. R68l5 remains the installed baseline.
