# R30 - BPMP/CCPLEX mailbox contract

A fixed 128-byte shared-memory layout carries one read-only request and
response, independent sequence publication, link generation, heartbeat
and a responder fault latch. It reuses the EOC1 framing and CRC.
The management responder exposes only PING and STATUS. Requester
rejects privileged opcodes before touching shared memory; responder
also validates the opcode. A corrupt request latches a fault until
explicit reprovisioning; a corrupt reply latches a requester-local fault.
There is no automatic retry or memory address embedded in the protocol.

One requester and one responder are assumed, with provisioning performed
only while both are stopped. Ordered coherent 32-bit bus callbacks are
mandatory. Physical memory mapping, cache maintenance, barriers, power
domains and guest isolation are platform responsibilities, not supplied
by this header. Heartbeat measures service progress, not wall time.

Acceptance: 131001 host assertions over 1000 generations. ARMv4T ARM7TDMI
and ARMv8-A freestanding compilation both pass. Three entrypoints occupy
1664 and 2168 bytes of text respectively in standalone objects. No
additional heap allocation. This is a contract and reference engine,
not an executing hardware mailbox or FreeBSD port. Existing R29 firmware
and SD are unchanged. Next gate: validated reserved shared memory and
coherency callbacks, independent peer scheduling and physical heartbeat
while the A57 guest executes; do not replace BPMP system firmware or
enable arbitrary remote control.
