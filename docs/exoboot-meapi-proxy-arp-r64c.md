# R64c - proxy-ARP ownership decision model

Offline policy for a qualified Proxy-mode uplink: a currently active guest
with an upstream or validated static lease and matching live address may
have a logical mapping from its assigned IPv4 address to the single uplink
MAC. Unknown addresses, the router, expired or released leases, inactive
guests, IPMI, and invalid senders are excluded. A mode change, new uplink
epoch, reissued lease or guest topology transition invalidates old decisions. No ARP learning,
packet generation, injection, physical I/O or live network changes.

The backend must independently validate physical ownership, conflict
evidence, upstream authorization and port separation. A binding is an
internal policy result, not proof that a router accepts multiple IPv4
addresses on the same station MAC. DHCP exchange, neighbor discovery,
actual ARP responder, bidirectional L3 forwarding and NAT remain unimplemented.
Management access remains isolated until a separate authenticated boundary
is qualified. R64d will add the IPv4 forwarding decision model.

Ten synthetic tests validate assigned-address scope, guest A/B/A,
expiry, release, static profile changes, mode and epoch, sender restrictions,
MAC validation and missing lease. No hardware acceptance claimed.
