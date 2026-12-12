# R64d - offline IPv4 routing and NAPT flow model

R64d consumes R64b qualified active leases and fabric generation. Proxy mode
preserves the guest address; NAT mode translates the guest source address
and transport port to a separate qualified uplink address. Exact reverse
peer tuples restore the guest destination. No unsolicited inbound traffic.
No IPMI forwarding or guest access to reserved local addresses. Bounded
128-flow table, TCP 300s and UDP 60s idle policy, no port reuse within the
coordinator, fail closed at exhaustion. Guest topology, lease reissue,
expiration, and network epoch changes invalidate flow state.

This is tuple-level simulation, not a TCP state machine or firewall.
No raw packet creation, checksums, fragmentation, TTL handling, ICMP, DNS,
DHCP wire negotiation, port forwarding, or physical transmission. The
future backend must validate real transport identity, uplink ownership,
address conflicts and independently authenticated management service.
Real NAPT needs port collision avoidance against other host services and
safe reuse/quarantine across coordinator restarts. Proxy mode cannot
distinguish delayed packets after an identical tuple is reused; no claim
of packet-level session isolation. Use a qualified existing networking
stack for live integration, not this Python model as firmware.

Eleven synthetic tests cover translation, exact return matching, isolation,
capacity, expiry, lease reissue, topology changes, invalid tuples, and
port exhaustion. No physical console or live network modified.
