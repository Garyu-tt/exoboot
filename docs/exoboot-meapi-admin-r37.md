# R37 - first cable-only update and input acceptance

R36 authenticated probe: PASS on physical Switch.
R36 reload command ACK and subsequent authenticated probe: PASS.
R37 adds authenticated MA_INFO (revision, active UI route, remote
pointer sample count, power permission), blocks power commands while
configuration is unsaved, and verifies the promoted image after rename
with best-effort restoration on failure.

Physical update from R36 to R37, no SD card attached to the PC:
509637-byte output/nyx.bin, SHA256
d10ab46cbb1c45955850d252e0b87a911c4176f4a537489a2da59ff96d28f65c.
Stage ACK and readback hash verified in 26.837 seconds.
Separate activate ACK, reload ACK, then MA_INFO returned
Revision=37 Route=7 PointerSamples=0 PowerAllowed=1.
Authenticated click at (120,194) selected Setup, followed by
Revision=37 Route=4 PointerSamples=3 PowerAllowed=1.
This confirms execution of new firmware and actual UI pointer delivery
on the physical console, without local input or card removal.
R36's activation preserved the prior firmware via its numbered fallback
rename; the fallback file was not independently read back.
Full shutdown/reboot, remote controller buttons/axes, persistence through
OS handoff, USB wake from off, automatic boot rollback and physical
interruption during FAT32 rename are still unqualified. R37's added
post-promotion check has not yet been exercised by a subsequent update.

Regression: ARM build, seven geometry checks, 20 route tests,
200 link sessions, 198005 broker checks, passive FSM, synthetic full
screen transfer, C/Python HMAC compatibility and Python admin tests PASS.

## Physical PMIC reboot acceptance

R37 before reboot: Route=4, PointerSamples=3, PowerAllowed=1.
Authenticated reboot command (POWER_OFF_REBOOT) returned Power ACK.
Exoboot Remote was present at first PnP sample (5.70s); physical
disconnect was not directly sampled. New authenticated info returned
Revision=37 Route=7 PointerSamples=0 PowerAllowed=1. End-to-end
verification completed in 9.4478771s, with no owner intervention.
Cold power-on from shutdown is explicitly out of scope per owner.
Retain reboot and reload as distinct commands; do not use poweroff
as a substitute for restart. Guest OS persistence remains unverified.
