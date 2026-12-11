# R71 - normalized FullMAC backend integration

Parent 1fc30665. Add a serialized adapter connecting the existing
FullMAC v109 decoder and cache to R69/R70 network manager.
Reuse the existing profile codec, DHCP Ethernet framing, ARP
probe and VirtIO RX/TX. Explicit backend epoch, cache sequence,
control-event sequence and uplink/guest generations prevent
stale observations selecting or affecting a new session.
Heartbeat expiry or unhealthy observation invalidates cache,
quarantines the backend and closes guest link. Clean detach
requires idle uplink and confirmed drain. Reattach requires a
higher backend epoch. No implicit recovery from uncertain retirement.
Separate management and guest MACs. No credential capture or
radio commands. Inputs remain trusted backend observations.

The existing platform qualification model includes DMA_DISABLED;
it is not valid evidence for an active DMA data plane. This
adapter does not convert that diagnostic state into runtime
permission. No new hardware qualification, firmware loading,
PCIe access, DMA implementation or register changes.

Ten end-to-end scenarios each native x86-64, AArch64/QEMU and
ASan/UBSan (56 synthetic outgoing frames per run): raw FullMAC
v109 WPA2 RSN fixture, cache publication, explicit profile match,
association observation, DHCP Ethernet, ARP and VirtIO synthetic
RAM queues; identity mismatch, invalid xid, stale events,
heartbeat failure, link loss, drain failure, malformed scan,
MAC collision and clean new epoch. Existing 410 session, 14
fabric, 363 transport cases native PASS, FullMAC parser including
all 65536 chanspecs PASS, visual 27, routes 34, MEAPI 240
(234 pass, six skipped). CI extended.

No production caller, no Nyx rebuild or device contact.
The adapter is not a physical FullMAC driver. A genuine hardware
data plane requires separately qualified platform ownership,
PCIe transport, firmware ABI, interrupt/DMA retirement and
credential provider. Real forwarding and native guest drivers
remain unimplemented. Next: prioritize reusable real backend
components and qualification evidence, not more GUI revisions.
