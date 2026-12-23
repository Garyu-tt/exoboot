# xHCI R09 - isolated bulk Normal TRB bridge

A provider-configured endpoint ring (DCI 2 OUT, DCI 3 IN) executes a single
Normal TRB with IOC per complete bulk phase. Uses R06 guest RAM and event
queue, R07 addressed-slot model and R08 MSC device/BOT/SCSI backend.
Validates cycle, bounds, permissions, and overlap with its ring, command
ring and event ring before any I/O. Reports Transfer Event with actual
residue, success, short packet or stall. On publication failure after I/O,
the binding is poisoned to prevent replay of a completed write.

Synthetic regression uses a provider-preconfigured slot and device, a
memory-backed disk, CBW/write/CSW and CBW/read/CSW, checks full payload,
short status event, denied output publication and overlapping buffers.
No physical storage access. Provider must serialize calls and keep all
bindings and mappings stable, prevent overlap with other endpoint/context
ranges, retire bindings before reset/reuse. No guest enumeration claim.

No EP0 Setup/Data/Status TRBs, Link/chain, context publication, real
doorbells, interrupts or guest PCI registration yet. R05 Run remains
disabled. Horizon OS remains out of scope.
