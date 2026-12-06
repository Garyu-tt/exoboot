# AHCI runtime adapter R16 (#9)
Composes PCI configuration ports and the existing single-slot SATA MMIO
controller. Fixed runtime-reserved BAR, rejects overlap with mapped RAM,
supports sizing probe but not relocation outside the reservation.
Delivers logical INTx transitions through a caller-provided callback;
masking, clearing, reset and stop reevaluate the level. No physical IRQ,
APIC, guest runtime registration or OS acceptance. Caller reserves BDF
and aperture, traps accesses, serializes vCPUs, owns the device object's
stable address, and flushes backing media before releasing it.
Optical packet path remains separate until second-port integration.
Host fixture traverses configuration -> MMIO -> guest RAM -> media and
asserts interrupt transitions. This is an internal API, not a Skrillex ABI.
