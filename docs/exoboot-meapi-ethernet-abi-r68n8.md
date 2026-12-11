# R68n8 - common Ethernet frame facade

Baseline e3fc88ae. Reuse the existing guest NIC, virtual switch,
IPv4 routes and bounded transport queues. New EthernetABI accepts
Ethernet byte frames on both ends for bridge, proxy and NAT.
Bridge preserves accepted frames. Routed path validates direct
unfragmented IPv4/UDP with fixed supervisor-supplied next-hop MACs,
checks IPv4 and optional UDP checksum, and uses existing tuple
translation to preserve payload, IP ID, DSCP/ECN and DF while
decrementing TTL and recalculating IPv4 and UDP checksums.
References RFC 768 and RFC 791:
https://www.rfc-editor.org/rfc/rfc768.html
https://www.rfc-editor.org/rfc/rfc791.html

Routed IP length capped at 1460 bytes by existing Packet storage;
bridge accepts existing 1514-byte Ethernet frames. UDP DHCP ports
excluded from data path; initial DHCP remains in separate models.
No TCP, ICMP, IPv6 routing, ARP discovery, fragmentation,
dynamic neighbor selection, VLAN or checksum offload. Not a
complete guest Ethernet device or production forwarding stack.
Use this facade exclusively on its synthetic transport queues.
No actual networking, sockets, driver, DMA or hardware changes.

Test all nine guest/forwarding mode combinations; malformed
frames, checksums, bounds, TTL, lease expiry, unmatched reverse
traffic, ownership and guest handoff. Initial test of address reuse
failed because inactive guest lease is deliberately reserved.
Corrected test to check conflict then explicitly release old lease.
Full MEAPI suite 217 tests: 211 passed, six skipped.
No console access or activation retry. Existing CI auto-discovery.
