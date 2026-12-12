# R68n10 - ICMP Echo frame translation

Baseline 803e49e1. Extend existing EthernetABI and IPv4Routes
to support ICMP Echo request and reply (RFC 792). No new stack.
Reuse bounded tuple flow table: Echo requests use identifier and
sequence as tuple fields, replies reverse those fields. NAT assigns
a unique translated identifier per request tuple within the
existing allocation lifetime; proxy preserves identifiers.
Zero identifier and sequence are valid. TCP/UDP validation unchanged.
IPv4 TTL and header checksum, and ICMP checksum are updated.
Only guest requests and matched upstream replies are accepted in
routed modes. Bridge remains transparent within existing L2 policy.
30-second idle expiry, lease generation and topology checks apply.

Five new test methods cover 27 role/mode/identifier combinations,
wrong directions and peers, malformed frames, size/TTL bounds,
expiry and distinct sequences. Full suite: 227 tests, 221 passed,
six skipped. Existing CI discovers tests. Synthetic host fixtures only.
No ICMP error translation, ICMPv6, real ping, ARP discovery, network
I/O or firmware changes. Fixed next-hop MACs and 1460-byte routed
IP limit remain. Per-sequence NAT allocation is a bounded model,
not production ICMP conntrack; identifiers not reused in a coordinator.
No console contact or retry of blocked activation.
