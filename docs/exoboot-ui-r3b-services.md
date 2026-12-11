# UI R3b - USB and Storage service viewport

Acceptance baseline R3a 40ed4d99. Migrate USB Device Services, Storage
Backup/Restore selectors and Maintenance to the persistent right
viewport. The common row renderer uses 420px action + 500px help,
64px height and 76px pitch, with a 980px content budget. USB has a
scrollable 840px content canvas, visible scrollbar and explicit Up/Down
header controls usable through the existing button-based focus path.
Native storage actions, partition identity, access policy and original
confirmation/progress handlers are unchanged.

Track the split window's own Back button, clear it on cleanup and
recover it after a nested legacy window closes. Sidebar routing uses
live hit testing before closing the split window. Legacy emuMMC manager
remains full screen because its refresh callbacks own its lifetime;
its common action rows were adjusted for the new pitch. Detailed
hardware, partition editors and active operation progress remain legacy.
No claim of full migration or actual input/rendering acceptance.

Tests: 26 route checks, 8 visual/geometry tests, 6 Python admin tests.
ARM Nyx 527797 bytes (+432 vs R3a); existing unused function and RWX
warnings. No device update or storage operation in this revision.
