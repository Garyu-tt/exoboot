# R68n22 - credential isolation lifecycle model

Baseline a4efc6b4. Offline C model around the R68n21 entry primitive.
PUBLIC -> DRAIN -> PRIVATE -> RESTORE -> PUBLIC.
Local initiation and monotonically increasing generation required.
Remote surface remains closed by policy throughout DRAIN, PRIVATE
and RESTORE. Enter only with trusted observations of drained pointer,
gamepad and LVGL release events, stopped capture, drained transport
TX, cleared delta state, blocked local screenshots and local origin,
plus ready synchronous consumer. Recheck before local events and
periodic supervisor ticks. Loss of evidence, confirmation mismatch
or cancellation wipes editor and enters RESTORE. Restore requires
explicit public framebuffer and wiped-secret observations in addition
to the drain evidence. Stale generations cannot reopen the surface.

Audit: bdk/usb/usb_gadget_exr.c owns screen_pixels, delta_base,
mux_link.screen and transport TX; screen source callback alone is
insufficient to qualify isolation. Pointer and gamepad state is
queued separately. gui.c has remote pointer reader, synthetic pad
path, LVGL release events, BMP screenshot via touch and capture
button, and EXR export. All must be accounted for before any actual
secret entry. Remote power/action paths require separate lifecycle
arbitration. Observations in this model are caller-supplied, not
measured hardware facts; no actual isolation or input attribution
implemented. No production call sites or USB/UI modifications.

1282 counted cases per x86-64, AArch64/QEMU and ASan/UBSan:
all 1024 evidence combinations for entry/restoration, all 256
private evidence combinations, successful synthetic consumer,
stale generation, mismatch, consumer readiness loss. MEAPI
239 tests (233 pass, six skipped). CI extended.
No firmware rebuild, console contact or changes to remote access.
Next: qualify transport and UI event drain in a synthetic harness
before connecting credential UI; real consumer remains unavailable.
