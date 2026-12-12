# UI R3f - nested detail navigation and emuMMC selection

Baseline R3e 80736546. Replace single global detail tracking with
bounded eight-entry stack, retaining the original signal callback per
window. Cleanup removes only the corresponding entry, including
out-of-order native refresh/deletion. Physical Back can recover the
parent close target. Sidebar navigation unwinds nested detail views
through the original close actions, stopping on occlusion, disabled
controls or refresh that does not reduce depth. Overflow falls back
to legacy full-screen geometry; normal depth is much smaller.

Move emuMMC selection into the right viewport. Raw partition and
file-based inventory use separate bounded columns. Original raw/file
selection and disable callbacks retained. Failure to mount or read
the partition inventory prevents enabling those actions; no storage
write is introduced. Clear selection pointer after close and refresh.

Acceptance: 26 route tests, 13 visual/geometry/logo/lifecycle tests,
6 Python MEAPI admin tests. New C lifecycle fixture executes the actual
extracted production stack and route functions against a minimal LVGL
mock, including 24 deletion permutations, disabled/occluded close,
refresh, overflow and invalid route. ARM Nyx 532309 bytes (+1312).
Existing unused-function and linker RWX warnings remain.
Active copy/restore/create operations intentionally retain full-screen
modal isolation pending safe compact progress layout and live testing.
No firmware activation, storage operation or hardware test performed.
R68l5 remains last confirmed device image; this is not a rendering
or physical controller acceptance.
