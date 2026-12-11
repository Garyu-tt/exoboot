# UI R3a - persistent split viewport and restored Obsidian palette

Owner feedback on physically booted R68l5: inconsistent legacy fullscreen
subwindows, unclear purpose of controls, grey appearance. R2 merge used
theme-derived colors and full-screen standard windows even for navigation
subpages. Restore fixed Obsidian shell surface, chrome, accent and text
tokens; preserve existing settings and native operations.

A separate detail-window constructor uses the right viewport (240,64,
1040x592). Boot Manager/Auto Boot and System Overview are migrated first.
Boot picker row widths are reduced, source and status labels bounded.
Sidebar uses route IDs and closes a live migrated detail through its
original callback before switching. Cleanup clears the tracked window
pointer. Native operations and specialist dialogs with full-screen fixed
geometry deliberately retain their original window size until migrated;
blindly shrinking them would clip controls and destructive confirmations.
Standard window chrome shares the palette. No changes to USB, PCIe
initialization, storage semantics or Safe branch.

Host source checks 26/26, visual/geometry and logo tests 7/7.
ARM Nyx build 527365 bytes (+1004). Existing build warnings remain.
These tests do not exercise actual LVGL rendering or physical navigation.
Follow-up: migrate USB, storage and detailed hardware pages one by one,
then verify live screenshots and controller back/route transitions.
