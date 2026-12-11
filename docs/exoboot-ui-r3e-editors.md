# UI R3e - partition and theme editors

Baseline R3d bd19b435. SD and eMMC partition editors now use the
persistent right viewport; the bar, size sliders, step buttons and
size values fit a 940px content panel. Notes wrap and the action area
moves below their actual height. Scroll extent includes the review
and flash buttons. Native partition-size callbacks, validation,
review/confirmation dialogs and write operations are unchanged.
The color theme editor also uses the right viewport, with 18 compact
presets, RGB/hue controls and a separate preview. The shell uses
Obsidian tokens for the factory pair and theme-derived surfaces and
accent for user-defined colors, rather than ignoring saved preferences.
Existing theme save and reload callbacks are unchanged.

Acceptance: 26 route tests, 11 visual/geometry/logo tests, 6 Python
MEAPI admin tests, ARM Nyx 530997 bytes (+1056).
These checks do not prove actual rendering, focus or storage behavior.
Existing unused-function and linker RWX warnings remain.
No target update or partition writes performed. Native operation
progress, emuMMC change/create, specialized modal workflows, and
physical visual/input validation remain. Custom theme preview is
still inherited from the old editor and needs actual comparison
against the saved theme on the target.
