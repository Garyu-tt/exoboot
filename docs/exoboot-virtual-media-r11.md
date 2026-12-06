# Virtual media R11 (#8, #9, #10)
Controller-neutral synchronous system disk and optical slots. Geometry,
bounded sector reads/writes and explicit flush use common block services.
Optical must be read-only 2048-byte sectors; system disk 512 or 4096.
Writable attachment requires write/flush support; detach retains device
on failed flush. No allocation, hotplug, physical media access or guest DMA.
This is an internal service, not a new persisted Skrillex ABI and not
a device controller. No AHCI/NVMe/ATAPI, interrupt or guest integration yet.
Future adapter must verify guest memory and controller semantics, enforce
exclusive backing-file ownership and negotiate with Skrillex.
