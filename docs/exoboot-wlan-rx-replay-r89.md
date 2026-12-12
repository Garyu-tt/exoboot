# R89 - shared EAPOL and DHCP receive replay

Parent 564ae884. Reuse the immutable MSGBUF RX completion
decoder, existing Ethernet envelope parser and network backend
to dispatch synthetic captures in the upstream WPA2 laboratory.
Require current backend epoch/uplink ticket and runtime liveness
when bound. Admit EAPOL-Key only during ASSOCIATING, with exact
local and selected AP addresses; malformed EAPOL never falls
through to DHCP. Non-EAPOL management ingress only during
ADDRESSING. Delivery to upstream is not cryptographic acceptance.
Capture ownership is supplied by the fixture, not inferred from
packet contents. Borrowed views valid only during callback.

The upstream station receives real protocol messages through
synthetic RX completions. DHCP OFFER and ACK share that replay.
ARP transmit and timer checks remain in the existing backend.
Reject pre-authentication DHCP, wrong destination, stale capture
generation, stale uplink ticket, EAPOL during addressing and
duplicate retired completion. Duplicate retirement faults replay.
No live MSGBUF ring or device DMA, no hardware key installation,
no online rekey or full data plane.

Acceptance: 80 ARMv4T/QEMU scopes and three crypto vector checks,
three native upstream WPA2 cases, 11640 MSGBUF replay cases,
114 network backend cases, 234 MEAPI passed, six skipped.
Existing upstream host recipe uses the updated fixture.
No remote CI verification. No Nyx candidate rebuild: replay
is not production runtime. Normal nyx.bin unchanged SHA-256
b19c5465d810e824866c1508526e436f6d260b377f6e40022d7a072295c49c8e.
No hardware contact or firmware installation.
