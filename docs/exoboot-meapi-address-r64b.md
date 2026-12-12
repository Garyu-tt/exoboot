# R64b - IPv4 lease coordination reference model

Independent IPMI/Horizon/Windows/Linux lease state using R60 Fabric.
Internal NAT/isolated modes allocate only from an explicit bounded pool;
bridge/proxy modes require an upstream assignment and never invent LAN
addresses. Static profiles reserve addresses across inactive guests.
Trusted backend supplies conflict-check evidence and monotonic time.
Guest transitions retain the IPMI address and reserve unexpired inactive
guest leases, but remove the inactive guest from the live address table.
Returning guests must obtain a new request and revalidate their assignment.
Network changes invalidate the coordinator and all outstanding requests.
Lease expiry, release, source validation and request replay rejection.

No DHCP packet parser, DHCP client/server, ARP probes, live address assignment,
routing, or device integration. No real DHCP exchange or hardware access.
The next step is the protocol adapter and proxy ARP reference model.
