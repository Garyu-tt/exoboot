# R10 — startup memory observation on reconciled Nyx

Base R09: 38420718dc0234b8afc33bbe510760275d4632aa.
Keep existing five-root navigation, hotkey, registry, MEAPI wire and native
clock policy unchanged. No new sampler or runtime hardware owner.

## Native path
nyx.c records the existing minerva_init return code and leaves the existing
minerva_change_freq(FREQ_1600) call in place. Before UI tasks begin, the boot
owner copies the Erista table through minerva_reader.h and startup_memory.h.
No pointer to the mutable BDK table escapes; no further polling occurs.
Mariko and unknown SoC remain unsupported by this reader. Init failure is
distinguished from unsupported, empty, invalid and observed tables; malformed
and partial tables never become visible observations. Startup state is not
live clock telemetry or an approved operating point. Device / Memory-Minerva
shows the separate observation and raw training marker. Existing telemetry
view remains a snapshot of the common registry.

## Host acceptance
Executed strict C11 with address/undefined sanitizers and non-PIE flags:
    cc -std=c11 -Wall -Wextra -Werror -pedantic -fsanitize=address,undefined -fno-pie -no-pie -Ibootloader/asmodeus tests/asmodeus/test_startup_memory.c -o /tmp/as-startup
    /tmp/as-startup
508 checks PASS (SoC/init/status matrix, null reader, invalid and duplicate
points, copy isolation). Exact tested/committed blob IDs:
startup_memory.h 3cad1a41bd11c10894bb8da07d4631103627dbfb;
test_startup_memory.c e5d294c84edaf45b61fca8832df41d8a78f082ba.
Re-ran prior host sources: 1480 capability, 100 mocked Minerva adapter,
302 registry projection assertions PASS. Source hashes match previously
ported test inputs; no new target execution implied. Total 2390 assertions
across these four runs; no sanitizer report.
Nyx source readback exact: nyx.c 096b67b55025b54d3a46a20e6027e6799611c532,
gui.c 44c1e183d0f146a3494786a9c40318780bc82b72.

## Remaining
arm-none-eabi-gcc/devkitARM absent in the local environment. Clang presence
does not establish the required devkitARM target build. No firmware build,
CI, emulator, physical test or deployment claimed. Need real target compile,
UI acceptance (seven Device rows and scroll), Erista/Mariko readback, current
upstream reconciliation, and supported Mariko data source. No tuning enabled.
