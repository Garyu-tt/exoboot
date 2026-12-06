# Dual AHCI runtime adapter R18 (#9)
A two-port device composes PCI configuration, fixed reserved BAR, disk
and optical MMIO ports and aggregate logical INTx callback. Relative
byte-oriented 32-bit MMIO adapters match the shape of a runtime bus
mapping without importing any external source. Tests check discovery,
both media transfers, shared level assertion until both port events
are cleared, masking, stop, and rejected accesses.
The existing single-port adapter is preserved. Caller owns stable
mappings, serialized execution, reserved BDF/BAR and media lifecycle.
No direct Skrillex linking, real APIC delivery, OS acceptance or physical
console tests. GPL compatibility and level routing remain open.
