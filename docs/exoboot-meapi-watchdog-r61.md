# R61 - bounded USB watchdog candidate

Scope: passive EDCI/XDCI enumeration and bulk-poll calls only.
The production firmware records completed polls, maximum duration and
completed calls at or over 5000 ms. Timing uses unsigned elapsed subtraction
to tolerate normal counter wrap. It does not detect an indefinitely hung
call until it returns. Counters saturate and are available to firmware
diagnostics via exo_usb_watchdog_status; not yet exposed in the web console.

The existing Tegra WDT4/TMR9 driver is reused by a separate lab-only
candidate (EXO_MEAPI_WDT_EXPERIMENTAL=1). Its source hook requests exactly
one guarded poll, consumes the trial before arming, and disarms on return.
Cancellation or teardown discards pending trials. The default build
cannot arm this timer; there is deliberately no production/UI/USB caller.
The candidate uses existing PMC reset mode, not Nyx FIQ restart. Actual
reset delay, recovery destination, DMA teardown and board-specific boot
behavior are unknown until measured. Do not treat a reset as proof of
successful recovery. No automatic reset loop.

Excluded: storage writes, image staging/activation, admin dispatch, GUI,
EP0 processing outside the guarded callbacks, USB initialization/teardown,
power transitions, OS handoff and guest execution. The guard is not an
independent resident BMC watchdog. R21 ownership constraints still apply.

Acceptance: native host C guard test with mocked arm/disarm (scope,
one-shot, timer wrap, exact threshold, saturation); added to CI. Full
default devkitARM build succeeded; experimental USB object compiled in a
separate build directory, not linked/deployed. Default Nyx 523913 bytes,
SHA256 d6a51c4f6a4c3bc532a3511e60f11cb4a29b3bad631c5842cad2e677f18a2e1f.
82 Python MEAPI, 25 route and 5 visual checks passed. Existing compiler
warnings remain. No live device operation. Before activation: qualified
local one-shot test, independent recovery, verified storage/DMA safety,
test both controller types, confirm no reset loop and measured timeout.
Safe R44 unchanged; prior firmware activation blocker persists.
