# R68n12 - guest-side gateway ARP

Baseline bc86f2ff. GuestArpPort wraps existing EthernetABI and
DynamicEthernetABI. Routed guest ARP requests for the configured
virtual gateway receive a local Ethernet/IPv4 ARP reply. Validate
the live guest lease, sender MAC/IP, target IP/MAC, opcode and
header. Broadcast and known-gateway unicast requests accepted.
No reply for arbitrary peers, unknown IPs or other endpoints.
Bridge delegates to its existing L2 path. No new route flow or
uplink packet for a local ARP reply.

Replies coalesce, have a five-second lifetime and are invalidated
on guest/lease/epoch changes. Bounded reply queue (8 entries,
effectively one distinct gateway reply per live guest); at most
four ARP replies before a queued data frame is serviced.
All accesses serialized by the trusted caller. Underlying ABI
queues must be used exclusively by this facade on guest side.

Six new test methods: six routed guest/mode combinations,
transparent bridge, malformed input, expiration, fairness,
lease changes and end-to-end simulated guest ARP -> UDP ->
upstream ARP -> reply in both routed modes. Full MEAPI suite
239 tests, 233 passed, six skipped; existing CI discovery.

No general same-LAN neighbor resolution, pre-address ARP probe,
DHCP integration, guest driver, physical ARP exchange, or
hardware changes. No console contact or activation retry.
Next: guest Ethernet device queue contract, VirtIO-net subset
and separate real backend qualification.
