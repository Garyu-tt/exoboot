# R28 - MEAPI logical channel broker

Single-owner, transport-neutral fixed-memory broker with four isolated
lanes: management, files, HID, guest. Each has four 512-byte payload
slots, an independent sequence and explicit FULL backpressure. A full
lane does not consume a sequence or another lane's capacity. The
scheduler prioritizes management for at most two packets when other
lanes are ready, then rotates among non-management lanes.

EMX1 header is 24 bytes: magic, channel, link generation, sequence,
length, CRC32. All words are little-endian; CRC covers header bytes
0..19 and payload. Malformed, stale and duplicate frames are rejected.
CRC and generation are not authentication. No opcode dispatch, guest
privilege, network listener or physical controller changes in R28.
The outer link must authenticate peers, negotiate a fresh generation,
stop old DMA before resetting queues, and acknowledge backpressure.
The broker is single-owner, not a shared-memory synchronization ABI.

Host: 198005 assertions across 1000 simulated cycles, corruption,
truncation, stale generations, independent queue capacity, FIFO and
backpressure. BPMP ARMv4T -Os compile of the three broker entrypoints:
884 bytes of text in a standalone object (not final linked size);
broker state 8360 bytes. No heap allocation. The broker is not linked
into the active USB path yet. R27 firmware and SD remain unchanged.

Next: transport adapter with a separate in-flight DMA buffer,
generation negotiation and nonblocking per-channel dispatch. Preserve
legacy manual EXR while validating the new protocol on hardware.
