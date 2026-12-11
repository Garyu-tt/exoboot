# R68n23 - credential transport integration harness

Baseline 0c59d9dc. Reuse existing meapi_link, meapi_mux,
meapi_pad, meapi_screen and credential_isolation in a synthetic
supervisor fixture. No production call sites or live USB access.
Exercise actual link cancel/step state transitions with a mock
transport stop callback; never retire pending buffers until stop
reports success. Fixture clears its own queues and delta buffers,
requires neutral simulated LVGL release, and computes evidence
from observed fixture state. No private input before all evidence;
no public restoration before a simulated public frame and wiped
editor. Eight individual evidence regressions during entry cause
abort and zeroization.

80 cases per x86-64, AArch64/QEMU and ASan/UBSan: nine RX/TX
state combinations times eight stop delays, plus eight faults.
Existing link tests: 200 simulated sessions, 48 ordered reads
across 12 windows. Isolation model 1282 cases; MEAPI Python
239 tests (233 passed, six skipped). CI extended.

The transport stop, actual DMA retirement, LVGL release,
local screenshot suppression, local origin and public frame
are synthetic observations; not proof of physical isolation.
No actual credential entry, production changes, firmware
rebuild, console contact, installation or activation.
Next: qualify real UI event provenance and local-only capture
boundary independently before any password backend binding.
