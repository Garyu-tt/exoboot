# Virtual USB mass storage R04

Bounded synchronous BOT transaction core over R03 SCSI and R02 media
lifecycle. Supports two logical units, 31-byte CBW, 13-byte CSW, explicit
data direction, tag and residue, reset-required state and a 64 KiB transfer
limit. A complete OUT transfer is required before any write. The selected
media generation is captured on CBW acceptance; replacing the device before
data execution rejects stale writes.

This is a strict subset, not complete USB BOT compliance. A controller must
assemble complete phases, provide bounce buffers, implement endpoint stalls,
short packets, class reset and GET_MAX_LUN, and map the remaining BOT phase
cases. Enumeration, xHCI/EHCI, guest notification, real OS recognition and
Skrillex integration remain unimplemented. No Horizon OS integration.

Host regression exercises two independent memory-backed disks, successful
read/write, residue, 512 short OUT lengths, malformed CBW lengths, stale
media generations and reset. Registered in existing CI; no hardware writes.
