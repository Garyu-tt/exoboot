# R68n9 - TCP Ethernet frame translation

Baseline a4e425e5. Extend the existing EthernetABI to accept
unfragmented IPv4/TCP alongside UDP. Preserve TCP sequence and
acknowledgment numbers, flags, window, urgent pointer, options
and payload. Validate minimum header, data offset, bounded option
framing and mandatory pseudo-header checksum; use existing
TCP tuple policy and NAT port mapping. Recompute IPv4 and TCP
checksums and decrement TTL on routed output. Bridge remains
transparent. UDP-only helper functions remain compatible.
Reference TCP header format: RFC 9293
https://www.rfc-editor.org/rfc/rfc9293.html

This is segment translation, not a TCP endpoint or stateful
firewall. Existing flow policy checks reverse tuples and expiry,
not SYN/ACK sequence validity or connection teardown. No live
network I/O, dynamic ARP, ICMP, fragmentation, checksum offload,
IPv6 routing, driver or hardware changes. Fixed next-hop MACs
and 1460-byte routed IPv4 size limit remain.

Five new test methods include nine guest/mode combinations,
truncations, corruption, options, payload/TTL bounds, reverse
tuple matching, lease expiry, maximum TCP header and flags.
Full MEAPI host discovery: 222 tests, 216 pass, six skipped.
No console contact or firmware activation. Existing CI discovery.
