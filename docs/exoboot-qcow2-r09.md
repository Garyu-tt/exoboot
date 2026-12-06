# QCOW2 read-only subset R09 (#10)
Standalone standard-cluster v2/v3 QCOW2 exposed as a read-only 512-byte
block device through the existing block API. Supports sparse zero reads,
explicit v3 zero clusters and two-level guest offset translation.
Refuses backing files, snapshots, encryption, dirty/incompatible features,
autoclear features, unsupported refcount width and compressed entries.
Bounds and basic active metadata overlap checks are not a full integrity
check: use qemu-img check on trusted images before attaching.
Caller owns immutable source and DMA-aligned scratch; one sector bounce
buffer avoids imposing alignment on output. No write, snapshot, repair,
full refcount validation, cache optimization, Nyx attachment or target
SD validation. CI includes synthetic malformed cases and byte comparison
against QEMU-produced sparse v2/v3 files.
Specification: https://www.qemu.org/docs/master/interop/qcow2.html
