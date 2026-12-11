# R68n7 - routed DHCP address broker

Baseline b9a321e1. Reuse the R68n6 initial DHCP frame decoder,
R68n5 guest interface, and R64b address coordinator. NAT selects
from the configured local pool; proxy accepts only upstream
reservation observations supplied by the trusted supervisor.
No local allocation on the upstream subnet. DISCOVER opens a
bounded transaction, REQUEST selects its fixed offer, and owner
confirmation is separate from guest input. Proxy requires explicit
upstream confirmation and both modes require conflict evidence.
Repeat discovery/offer preserves transaction identity. Expiry,
handoff, network changes and abort invalidate old operations.
Late address conflicts are rejected by the existing lease layer.

Offer metadata is not a wire DHCP reply. No DHCP relay/server,
upstream reservation acquisition, packet generation, actual
address-conflict probe, network I/O, authentication or physical
driver. The supervisor must supply the actual remaining confirmed
lease lifetime and upstream configuration in production. This
revision does not establish DHCP interoperability or implement
renew/rebind. Bridge adapter remains unchanged.

Eight test methods cover both modes for all three guest roles,
authority separation, offer selection/replay, conflicts,
retransmission and topology changes. Full MEAPI test discovery
209 tests: 203 pass, six skipped. Existing CI auto-discovery.
No console contact, firmware change or activation retry.
