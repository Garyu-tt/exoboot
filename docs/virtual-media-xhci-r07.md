# xHCI R07 - isolated slots and input contexts

Optional provider binding to the R05 register model enables R06 command
processing for Enable Slot, Disable Slot and a restricted Address Device
proof. Two slots, slot ID completion, exhaustion, reuse, direct high-speed
root ports and EP0 input-context validation. State is committed only after
event publication. Invalid port, duplicate address on a root port, missing
context, guest memory permission failure and overlapping ring ranges fail.

This is NOT a complete implementation of Address Device: no DCBAA or
output context writes, no SET_ADDRESS control transfer, no guest-visible
USB address assignment, no endpoint scheduling. BSR, hubs, streams and
other context layouts are unsupported. Provider must serialize and retain
stable register and guest-memory models. R05 remains halted and unregistered.
No HOS integration. Host regression added to existing CI.
