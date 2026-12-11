# R68n11 - upstream router neighbor resolution

Baseline 257eabe4. Add an optional dynamic upstream next-hop
adapter over existing EthernetABI, IPv4Routes and transport queues.
RFC 826 Ethernet/IPv4 ARP request and reply framing:
https://www.rfc-editor.org/rfc/rfc826.html

One configured upstream router, qualified source IP and uplink MAC.
NAT requires the existing NAT source IP and nonoverlapping subnet;
proxy requires the configured upstream subnet/router. The trusted
supervisor supplies independent reply verification. Match an active
probe, addresses, Ethernet/ARP MACs and header; reject unsolicited
updates, local virtual MACs and source-address overlap with live or
reserved endpoints. Five-second probe window, 60-second neighbor
cache, invalidation on lease generation or guest handoff.
Queued datagrams are not drained until a current router MAC exists.
No automatic retries or background processing; caller drives probes.
Only bounded in-memory frames returned to caller. Not an actual ARP
service or protection against a malicious upstream. No general
neighbor table, same-LAN direct-peer routing, guest-side ARP replies,
gratuitous ARP, IPv6 NDP or physical I/O. Existing static ABI remains.

Six new test methods, including NAT/proxy round trip, malformed and
unsolicited replies, timeout/refresh, lease and guest changes,
source reservations, ownership and configuration. Full MEAPI host
suite 233 tests, 227 passed, six skipped. CI auto-discovery.
No console contact, firmware modifications or activation retry.
