# R68n5 - guest Ethernet facade

Baseline R68n4 3005bfee. Operator direction: physical WLAN
association remains a platform resource. Guests see a virtual
Ethernet cable rather than handling Wi-Fi credentials separately.
Use the existing R60/R64/R66 fabric, address coordinator, forwarding
and WLAN control-plane models rather than a second network stack.

GuestNICService allows the active guest to open its stable MAC
interface before address assignment. Model carrier and IP data
readiness are distinct. The guest submits a local address request,
and the trusted supervisor supplies separately observed address
authority, conflict evidence and lease lifetime. Bridge/proxy use
upstream authority, NAT/isolated use the existing local allocator,
unless an explicit static profile is configured. No local DHCP
server on an upstream LAN. The facade exposes no WLAN credentials.
Network or topology transitions invalidate handles; guest handoff
keeps the modeled physical owner, network epoch and IPMI lease.
A guest returning later keeps its MAC but must obtain a live address.
After address expiry, carrier remains modeled up, data path stops.
Only one guest at a time, as in the current fabric model.

Bridge data is an Ethernet byte frame. Proxy/NAT data remains the
existing synthetic IPv4 tuple API; not yet a uniform frame-level
guest ABI. Isolated mode has no modeled upstream data path.
No DHCP frames/server, actual link, radio association, physical
forwarding, VirtIO device, guest driver or resident firmware added.
Guest handles are local object identities, not authentication.
Next: DHCP bootstrap frame adapter and uniform Ethernet guest ABI,
with real backend qualification before deployment.

Eight new unittest methods including all 12 guest/mode combinations.
Full MEAPI test discovery on host: 190 tests, 184 passed, six skipped.
Existing CI discovers these tests automatically. No console access,
firmware change or retry of previously blocked activation.
