# Framebuffer packets R03 (#11)
Portable outbound chunk payload for EXR v1 FRAME_CHUNK. Seven little-endian
32-bit fields: frame ID, width, height, pixel format (1 XRGB8888 little-endian,
2 RGB565 little-endian), first row, row count, packed row bytes.
No stride padding is transmitted; max 65536-byte payload and 4096x4096
geometry. Source must be a stable CPU-visible snapshot. No capture, USB
transport, compression, authentication or input. The future Nyx adapter must
establish actual format/orientation, cache synchronization and local consent.
Receiver must check frame consistency and completeness across chunks.
