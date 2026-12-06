# PCI type-0 configuration prototype R14 (#9)
Internal configuration-space function for a future SATA AHCI controller:
vendor/device supplied by caller, class 01/06/01, 4 KiB 32-bit BAR5,
BAR sizing probe, memory-space/bus-master/interrupt-disable command bits.
Checks aperture translation and alignment; no physical PCI access.
No allocated device identity, guest bus registration, AHCI register engine,
MSI/MSI-X or IRQ routing. Runtime must reserve address space, prevent
overlap with RAM/devices, and validate bus master before dispatch.
Do not expose AHCI capability until controller and OS acceptance pass.
Host configuration tests only.
