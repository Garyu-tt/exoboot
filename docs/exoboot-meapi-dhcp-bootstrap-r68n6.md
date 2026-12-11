# R68n6 - guest DHCP bootstrap for direct bridge

Baseline R68n5 6232645d. The previous data gate required a live
address before any packet forwarding. Add a separate offline
bootstrap path so initial DHCP exchange can precede that gate.

References: RFC 2131 (https://www.rfc-editor.org/rfc/rfc2131.html)
and RFC 2132 (https://www.rfc-editor.org/rfc/rfc2132.html).
Parse bounded Ethernet/IPv4/UDP/BOOTP envelopes, IPv4 and optional
UDP checksum, ports, transaction ID, client MAC, DHCP options,
and initial direct-LAN DISCOVER/OFFER/REQUEST/ACK or NAK. Reject
fragmented, malformed, duplicate option, overload and unsupported
frames. Limit eight observed offers and 30 seconds per transaction.
Client selects a previously observed offer; ACK must match server,
address, subnet, gateway and existing lease policy. Trusted local
supervisor must separately provide address-conflict evidence.
Only then accept the address through the existing coordinator.
No local DHCP server or fabricated lease on the upstream LAN.
Owner/epoch/guest handle changes invalidate pending transactions.

This is a deliberately restricted reference adapter returning
validated immutable frames to the caller, not an actual NIC,
DHCP relay or forwarding daemon. No live network I/O. Direct
server replies only (no giaddr, no source/server-ID difference),
initial broadcast acquisition only, no renewal/rebinding, no
IPv6, option overload, VLAN, or complete RFC interoperability.
A matching DHCP reply is not authenticated; production must
qualify the upstream and packet transport. Proxy/NAT DHCP paths
and guest driver integration remain separate. No console access,
firmware changes or retry of blocked activation.

Tests include all three guest roles, direct DORA, truncations,
checksums, options, multiple offers, conflict/authority, timeout,
NAK, topology changes, retransmission and ACK configuration.
Existing MEAPI CI test discovery includes the new tests.
