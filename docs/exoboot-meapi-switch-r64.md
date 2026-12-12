# R64 - virtual Ethernet switch reference model (R64a)

Pure in-memory Ethernet forwarding; no socket, TAP, radio or hardware I/O.
Fixed source MAC per active guest, explicit port tokens and bounded queues.
In qualified transparent-bridge mode only, guest frames can go to the uplink
and upstream unicast/broadcast can be delivered to the active guest. Inactive
guest ports, stale generations, invalid source MAC, malformed frame size and
unsupported EtherTypes are rejected. Guest A->B->A transitions invalidate
tokens even when the scheduler did not observe the intermediate guest.
Any topology change flushes queued frames. Existing R60 IPMI logical
address/profile is not changed by switching guests.

Management plane isolated by default: no guest or uplink path into IPMI,
and no management transmission through this switch until a separate
authenticated management service/egress policy is qualified. The switch
is not a complete firewall; real packet filtering, authenticated port
identity and isolation must be enforced by the eventual transport.
A standalone bounded priority queue model demonstrates reserved management
capacity and four-packet burst fairness. It is not wired to an IPMI endpoint.

Proxy and NAT modes deliberately do not forward raw Ethernet upstream.
DHCP, ARP proxying, IPv4 routing, NAT, IPv6/multicast policy, actual packet
transport and management service integration remain separate milestones.
The reference model accepts Ethernet headers but does not validate L3/L4
checksums or payloads. No live configuration or device changes.

Validation: nine synthetic tests cover roundtrip, broadcast isolation,
source validation, queue limits, stale port capabilities, mode and network
changes, priority/fairness. R64a is not a working router or Wi-Fi driver.
