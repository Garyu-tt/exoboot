# Obsidian R12 - explicit contextual action effects

Baseline R11 f8bc2a56. Add twelve explicit effect labels to the
existing right-column help for primary pages and service selectors.
READ, EXPORT, WRITE, OVERWRITE, CONFIG, BOOT, EXTERNAL, SESSION,
POLICY, MENU, UNAVAILABLE and POWER are text labels with distinct
colors, not inferred from a button name. Restore selectors explicitly
distinguish overwrite from backup export. USB targets following the
eMMC access policy are marked POLICY rather than read-only. Disabled
hardware and unimplemented runtime functions are marked unavailable.
Diagnostics with optional exports are distinguished from read-only
snapshots. Setup retains its existing nonexecuting focus help.

Only descriptive strings and label recoloring changed. Native row
callback sequences were compared before/after in seven frontend
sources and match. No new input owner, storage operation, privilege
or confirmation mechanism; effect labels are informational and do
not enforce access policy. Actual warning and confirmation handlers
remain the original native handlers.

Acceptance: 34 route checks, 14 geometry/lifecycle checks, 6 MEAPI
Python checks. ARM Nyx 537557 bytes (+344 vs R11).
SHA256 a02f57820e5ac65d25c43441bda7e1ae9e8b041e9354bda0943a1c3e91fe0499.
Existing unused-function and linker RWX warnings remain. Physical
font fit, text contrast and controller behavior are not yet verified.
No device update or storage operation performed.
