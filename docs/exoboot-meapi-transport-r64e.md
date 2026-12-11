# R64e - integrated synthetic network transport

Compose R64a switch and R64d routing with R64b lease coordinator.
Bridge mode transports synthetic Ethernet frames; Proxy/NAT use immutable
TCP/UDP tuples with bounded opaque payload. Separate 16-entry TX/RX queues.
Check capacity before creating flow state. Revalidate queued flows before
dequeue; expiry, guest A/B/A, lease reissue and network epoch invalidate
old work. A new network requires explicit coordinator construction.

Local diagnostics have their own 16-entry queue and a four-item priority
burst with data-work notification. They are fixed-shape telemetry, not
IPMI commands or network management packets. The scheduling model does
not measure throughput, implement a wire-level QoS discipline or
actually service data on the notification; caller must drain queues.
Management traffic remains isolated, no remote listener or device access.

No real radio, TAP, sockets, packet injection, DHCP negotiation, actual
checksums, TCP state or firmware integration. Existing R64 limitations
remain. Eleven synthetic tests cover bridge and routed round trips, bounds,
generation invalidation, flow expiry, isolation and local fairness.
Next: shared WLAN profile contract, persistence and protected credential
references. Real transport/driver qualification remains a separate gate.
