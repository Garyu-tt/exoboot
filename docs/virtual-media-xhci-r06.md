# xHCI R06 - bounded command and event ring proof

Uses existing guest_memory.h for all reads/writes; no host pointers from
guest TRBs. Single provider-configured command segment, one event segment,
16-byte TRBs, cycle ownership, command completion events and event cycle
wrap. No Op succeeds; unsupported commands report TRB Error. Link TRBs
stop the proof without following pointers. Full event queue refuses new
commands. Explicit provider acknowledgement frees consumed event entries.
No state advances on failed event publication.

This is an isolated synchronous proof, not an xHCI driver-visible ring
implementation. Provider must serialize accesses and own stable disjoint
RAM mappings; test-only permission change exercises the failure path.
CRCR/ERST/ERDP registers, Link traversal, Enable Slot, Address Device,
device/endpoint contexts, port events, IRQ, transfer ring and BOT binding
remain pending. R05 Run remains refused. No guest PCI registration or HOS
integration. No real device access. Host test added to existing CI.
