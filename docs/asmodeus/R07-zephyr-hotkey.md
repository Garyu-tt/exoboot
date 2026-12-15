# ZEPHYR R07 — native Capture + Home chord

Tracks #265; draft #266. R06 base db45a4374611c04f1b16128ed21e095c5d7080af.

## Behavior and scope
- Physical Capture + Home is recognized before native screenshot handling.
  Capture-first waits up to 150 ms for Home; Home-first is accepted whenever
  Capture is subsequently pressed while Home remains held. Both orders require
  simultaneous held state at a poll. A short standalone Capture tap fires on
  release; a held Capture fires once when the window expires. Nyx has no
  separate Home action in the examined path; no new standalone Home behavior.
- Both buttons must be released before another toggle. Re-arm on a neutral
  physical sample after loss/change of controller connection or remote input.
  Remote virtual-pad screenshot behavior is retained; no remote chord route.
- Root ZEPHYR opens/closes only on the native base screen or ZEPHYR root,
  not nested screens, modal dialogs, debug console or reload. Compare direct
  child identities captured before startup dialogs; cursor and focus
  decorations are excluded. Closing uses the existing live selectable close
  callback and hit test. This conservative UI guard is not a security boundary;
  unexpected native UI changes can suppress activation.
- No hardware policy, network activation, storage action or OS handoff change.
  Approved wind SVG is unchanged and still not rendered in Nyx.

## Acceptance
Actual local host run:
    cc -std=c11 -Wall -Wextra -Werror -pedantic -fsanitize=address,undefined \
       -Iexoboot/zephyr tests/zephyr/test_chord.c -o /tmp/zephyr-chord
    /tmp/zephyr-chord

2425 checks PASS; no sanitizer diagnostics. Tests cover capture-first timing
0–300 ms, held/release sequence, Home-first, disconnect/rearm, short tap and
32-bit clock wrap. Exact tested blob identities matched repository readback:
chord.h 29162bc354e325a6d854d5b5d6c368bbd8a4e211;
test_chord.c ba0aa9dbc9af89f022be8cd0d437fbd32c79312b.
GUI source readback was exact (blob 22d164035073efcd4ed939fa58bcb139a1fd2e82).
Host tests do not exercise LVGL, native Joy-Con polling or modal matching.
No target compilation, emulator, CI or console test was performed for R07.

## Required before merge
Build Nyx with real toolchain and verify base screen startup, physical Joy-Con
and Lite reports, screenshot timing, modal and nested-view blocking, remote
pad behavior, release/cursor handling and startup dialogs. Verify actual
timing and adjust 150 ms if necessary. Render the approved wind icon using
the existing Nyx renderer in the next UI milestone. Runtime OS input/display
adapters, Mariko provider and MEAPI capability publication remain open.
