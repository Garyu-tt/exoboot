# R68n13 - direct split virtqueue primitive

Baseline 06b1216e. Reference OASIS VirtIO 1.2 section 2.7:
https://docs.oasis-open.org/virtio/virtio/v1.2/virtio-v1.2.html

Portable C header-only primitive using existing guest_memory.h.
Modern little-endian direct descriptors, power-of-two queue
size 1..64, maximum 4096 bytes across one chain. Validate
alignment, ring ranges and permissions, descriptor direction,
index delta, cycles, chain lengths, and overlap with queue
metadata or other chain buffers. TX copies into a trusted
bounce buffer and publishes used length zero. RX copies
exact requested bytes, leaving unused buffer tails untouched.
Short or invalid chains do not consume entries or mutate
the guest RAM or output. Used and available indices wrap.
Generation is a caller-supplied lifecycle identifier.
Provisioning requires initially empty rings.

Scope: synchronous quiesced synthetic RAM, trusted caller
owns queue state, immutable nonaliasing mappings and separate
bounce storage. No concurrent guest memory access or memory
barriers implemented. Caller must isolate queues from each
other; no cross-queue reservation manager. No indirect,
packed rings, EVENT_IDX, interrupts, feature negotiation,
VirtIO-net header or PCI/MMIO device, hardware DMA, guest
driver or physical network. Not a full VirtIO implementation.
Existing command IPC is intentionally unchanged.

65562 counted cases each on x86-64, AArch64/QEMU and ASan/UBSan,
including exhaustive 65536 descriptor flag words, scatter-gather,
bad ranges, overlap, loops, permissions, short buffers, maximum
chain and index wrap. Existing guest RAM tests pass; MEAPI
suite 239 tests, 233 pass, six skipped. Added guest-memory CI.
No console access, firmware activation or physical device changes.
