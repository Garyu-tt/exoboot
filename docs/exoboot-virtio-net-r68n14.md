# R68n14 - modern VirtIO-net frame queue adapter

Baseline f89848c4. Reuse the C split virtqueue and guest RAM
primitives. Reference VirtIO 1.2 section 5.1.6:
https://docs.oasis-open.org/virtio/virtio/v1.2/virtio-v1.2.html

One RX/TX queue pair, modern 12-byte virtio_net_hdr, no offloads.
TX checks frame length and rejects nonzero flags or GSO type,
ignores unused hint fields, gathers descriptors and submits the
Ethernet frame to a trusted synchronous sink. A busy sink leaves
the chain pending, with no guest RAM mutation. RX prepends a
zeroed header with num_buffers=1 and scatters the frame to the
validated writable chain. Both queue metadata regions are
protected from descriptor data overlap in either direction.
RX short buffers and malformed chains leave indices unchanged.
Invalid chains require caller recovery; no automatic reset.

Scope: serialized quiesced guest RAM, stable maps, trusted
non-reentrant sink, nonaliasing host buffers. No feature
negotiation, device configuration, PCI/MMIO registers, IRQ,
guest driver acceptance, DMA, concurrent guest execution,
or physical network. The sink is a C frame callback contract,
not yet linked to the Python MEAPI Ethernet backend. No
advertisement of usable platform network capability.

67049 counted cases on x86-64, AArch64/QEMU and ASan/UBSan:
all frame lengths 14..1514, all 65536 flag/GSO combinations,
split headers, cross-queue metadata overlap, backpressure,
short RX, stale generation and invalid layouts. Existing split
queue regression 65562 cases; MEAPI 239 tests (233 pass, six
skipped). CI guest-memory job extended.
No console contact or firmware changes.
