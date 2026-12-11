# R60 - MEAPI Network Fabric reference contract

Operator direction: one physical WLAN owner, common WLAN profile store,
separate IPMI and guest virtual NICs; retain the selected network across
guest transitions when a resident backend is actually available.

## Model and scope
The Python model is deterministic and performs no hardware, socket, radio,
credential or OS configuration I/O. It defines stable locally administered
MACs from a persistent device identifier, one physical owner and generation,
IPMI plus one active guest, independent IPv4 profiles keyed by opaque network
identity, forwarding mode and role. Guest switch removes old guest address
but preserves IPMI and uplink. Network attachment/release invalidates prior
leases. Duplicate/static conflicts, unusable subnet addresses, stale owner
and unqualified mode requests are refused. Conflict validation is an explicit
input from a future backend, not a real ARP probe. No real DHCP, ARP, NAT,
routing or bridge implementation is claimed.

## Uplink selection
Prefer a true bridge only after validating four-address support on both ends.
Proxy routing requires actual upstream acceptance, DHCP/ARP interoperability
and address-conflict checks; do not promise transparent Ethernet semantics.
Otherwise use NAT on a separate private subnet, or isolated local networking.
No automatic fallback may silently retain old addresses in a new subnet.
IPv6 NDP, multicast, broadcast, roaming and enterprise WLAN need separate tests.

## Control plane
Define WLAN scan/status/connect/disconnect/profile/event operations apart
from packet TX/RX. Report actual SSID/BSSID/channel/security/RSSI from the
physical backend. Network identity should distinguish unrelated networks with
the same SSID. Credential references belong to a protected backend store,
never to the model/status or browser logs. One association is shared; a guest
network change is a global operation and can interrupt IPMI. Notify other
clients and require explicit policy for that transition. Preserve IPMI's
address/profile when only the active guest changes.

## Resident implementation gates
R21 source audit remains binding: BPMP already participates in HOS/L4T boot,
power, DRAM and thermal management. No assumption of independent resident
CPU, continuous Wi-Fi or stock Horizon compatibility. First qualify hardware
ownership, firmware/driver reuse and memory isolation in preboot, then a
cooperative guest; do not replace BPMP firmware blindly. Virtual FullMAC
adapters for Linux/Windows and Horizon wlan/nifm compatibility are separate
guest projects. VirtIO-net alone does not expose WLAN scanning. Prioritize
management traffic with bounded queues and measure CPU/throughput before
choosing execution placement. Preserve independent USB fallback.

## Milestones
R60 inserts the network contract before the hardware watchdog milestone.
Next: qualify an opt-in watchdog only after auditing recovery and storage
operations; then transport ownership/handoff, preboot radio backend, virtual
packet queues, WLAN adapters, network management policy, and actual device
acceptance. This revision does not implement or enable Wi-Fi or watchdog.
