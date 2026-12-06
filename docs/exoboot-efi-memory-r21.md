# EFI memory model R21
Internal 4 KiB page allocator and bounded sorted memory map, initialized
from a caller-owned conventional RAM arena. Exact address or first fit,
whole-allocation free and conventional coalescing, monotonic map keys,
40-byte EFI_MEMORY_DESCRIPTOR v1 serialization and stale-key rejection
at exit. No RAM mapping, reservation of real firmware/MMIO regions,
AllocateMaxAddress, partial FreePages, pool allocator, runtime services,
EFI ABI entrypoints or guest execution. Caller must reserve all occupied
memory before exposing a map. Synthetic regression only.
