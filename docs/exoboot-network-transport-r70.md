# R70 - Ethernet transport integration reference

Parent f4b425ed. Connect existing R69 network fabric to a
serialized Ethernet callback seam. Port the repository Python
direct-LAN DHCP envelope subset to C: Ethernet II, IPv4, UDP
checksums and framing, source/server identity, transaction and
destination validation. Reject truncated packets, fragments,
unsupported headers, relay and nonpadding bytes after END.
Busy transport does not consume a DHCP transmission attempt.

Add three bounded ARP conflict probes before committing the
DHCP address. Conflicting sender or simultaneous probe causes
draining. Require explicit backend confirmation of complete
ingress coverage; silence alone is not hardware proof. This is
a reference probe subset, not full RFC 5227 implementation:
no randomized timing, announcements or ongoing address defense.
No automatic recovery or assignment on conflict.

VirtIO TX/RX reuse existing queue implementation. Separate
management and guest callbacks, validate guest source MAC,
restrict guest RX to its MAC or broadcast, require session and
guest generations. Backend still owns endpoint classification,
actual forwarding and queue retirement. No multicast support,
real bridge/NAT/proxy forwarding or hardware driver. Link loss
event clears address state and immediately disables guest link.

363 new transport cases, 410 session and 14 fabric cases each
native x86-64, AArch64/QEMU and ASan/UBSan (2361 runs).
Test complete synthetic DORA, ARP checks, conflict, accepted
and busy sends, frame corruption/truncation, stale generations,
actual VirtIO synthetic RAM TX/RX and link loss. CI extended.
Regression: visual 27, routes 34, MEAPI 240 (234 pass, six
skipped), SD/WLAN 22, FatFs 47. No production client linked;
Nyx not rebuilt. No hardware contact or installation.
Next milestone: backend integration contract and qualification
with a real supported transport, rather than additional UI work.
