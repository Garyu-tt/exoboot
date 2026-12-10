# R35 - provisioned USB screen capture and session renewal

R34 physical host successfully established USB HELLO, but timed out
without a snapshot. The next HELLO produced a pipe error. R35 removes
the local per-frame arming and gesture requirement. With the owner's
existing usb-mux-test.bin provisioning, the preboot UI registers a
fixed framebuffer source; MS_CAPTURE requests one snapshot immediately.
No screen source in unprovisioned or non-multiplexed mode. VOL+/VOL-
disables discovery and the source. Existing local screenshot behavior
is restored. The screen service is read-only, cable-local and does not
grant access to arbitrary memory or guest OS surfaces. VID/PID and
generation are not authentication; use only the trusted physical host.

A new valid HELLO with a fresh generation is accepted on the current
link when TX is idle, clearing old queues and screen ownership. An
uncompleted TX has a 5-second bound, then existing stop/reconnect.
The driver-level DMA retirement guarantee still needs hardware
qualification. No changes to bootloader power, guest OS or network.

Acceptance: 200 simulated sessions including 200 same-link renewals
and snapshot invalidation; 198005 broker checks; passive state machine;
full 3686400-byte frame in 7373 slots; unavailable provider, bad
capture length, busy snapshot, repeated capture; Python 3 screen and
4 USB tests; firmware build and 7 geometry checks. Physical capture
and renewal are not yet verified. Raw capture bandwidth remains limited.
