# UI R3c - diagnostic and emuMMC detail views

Baseline R3b 90732839. Migrate Battery/Power, BootROM, emuMMC Manager,
and ISO/virtual disk inventories into the existing right viewport.
Battery and charger/USB-PD sections are stacked vertically with two
label/value columns (460 and 440 pixels); content height is derived
from actual LVGL label heights. BootROM uses measured text height.
Both use shared Up/Down header buttons and automatic scrollbar.
Media inventory has bounded wrapped labels and a scrollable canvas.
emuMMC manager preserves native configuration and existing refresh
callbacks, bounds path labels, and clears the tracked manager pointer
on close and refresh. Original action handlers remain intact.
No new PCIe register access, storage operation or firmware activation.

Remaining legacy fullscreen views: Hardware/Fuses, detailed eMMC
and microSD, emuMMC creation/change workflows, partition editor,
specialist dialogs and operation progress. These require layout
migration rather than simply shrinking their window. Source and
geometry tests do not prove physical navigation or visual rendering.

Acceptance: 26 route checks, 9 visual/geometry/boot logo tests,
6 Python MEAPI admin tests, ARM Nyx build 528877 bytes (+1080).
Existing unused-function and RWX warnings remain. No target update.
