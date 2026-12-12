# R112 - shared experimental watchdog ownership

A/B trial watchdog and USB scoped watchdog now share the same
cooperative ownership contract. A generation token binds ownership
to a specific acquisition; stale tokens and cross-owner release fail.
A/B arm/stop acknowledgement failures quarantine the lease. The older
USB provider uses void callbacks, so it conservatively quarantines the
lease after disarm rather than treating a call as proof of hardware stop.
A blocked USB watchdog trial is consumed without arming; ordinary
polling continues. Poll completion now propagates guard failure.

BDK exposes a runtime lease object; the USB candidate uses it.
The A/B guard accepts the same lease but still has no physical provider
or production caller. Legacy panic and early IPL watchdog paths are
not mediated by this lease. It is cooperative, not an IRQ-safe lock
or evidence of hardware ownership across IPL/Nyx handoff. No reset,
arm command, or new hardware timer write path added.

Host watchdog and selector tests PASS: ownership conflict, stale token,
quarantine, sequence exhaustion, 64 proof masks and rollback regression.
Native IPL 111036 bytes, Nyx 599853 bytes, build PASS.
Nyx SHA256 b78d3309866132d09e9476425466bd347634eab69ece7904c69b02c29f0d2bc1.
USB enumerated before work. No deployment; previous blocked operation
not retried. Physical recovery, Safe build and hosted CI unverified.
