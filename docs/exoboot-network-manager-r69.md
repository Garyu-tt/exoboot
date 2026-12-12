# R69 - unified preboot network control-plane reference

Parent dcf20178. Consolidate WLAN profile selection, association
confirmation, initial DHCP acquisition, mode selection and
VirtIO-net guest handoff. Reuse existing scan cache and canonical
profile codec, VirtIO configuration and queue implementations,
and the R60 forwarding-mode contract. No driver commands,
credential acquisition, device or firmware update changes.

Network session: explicit generation, association identity,
bounded association/address/drain phases, lease expiry, fail-closed
retirement. Require trusted backend authentication, exclusivity,
address-conflict and forwarding observations. These are inputs,
not hardware qualification. Reject changed topology on renewal.
Bridge and proxy require corresponding evidence; mode selection
does not implement packet forwarding. Initial DHCP DORA builds
BOOTP payloads and validates OFFER/ACK, transaction ID, MAC,
server, required options, address and subnet. Bound retransmission
and lease lifetime. No socket transport, DHCP NAK handling,
T1/T2 renewal/rebinding exchange, classless routes or IPv6.
Lease time is reduced by delay before commit. Transport must
verify UDP ingress and supply a fresh transaction ID.

Fabric: explicit profile selection, matching SSID and security,
one guest role (Horizon/Linux/Windows), independent guest MAC,
generation and queue state; old guest must be stopped and queues
retired by supervisor. Guest forwarding binding is per uplink
generation. Expired/disconnected uplink blocks queue operations.
Management address is not assigned to the guest. No real OS
handoff, virtual PCI, interrupts, or physical WLAN implementation.
Public metadata is not a credential authorization.

410 session/DHCP cases plus 14 fabric integration scenarios each
native x86-64, AArch64/QEMU and ASan/UBSan (1272 runs). Actual
VirtIO queue TX/RX exercised using synthetic guest memory; DORA
responses synthetic. CI extended. Regression: visual 27, routes
34, MEAPI 240 (234 pass, six skipped), SD/WLAN 22, FatFs 47.
No production client linked, so Nyx binary not rebuilt. No physical
target contact, installation or SD writes. The next substantial
milestone is qualified backend/transport integration, including
link events, DHCP UDP framing, credential provider, and packet
forwarding, not additional standalone UI revisions.
