# Guest-visible media R37
Bind two fixed read-only Block I/O interfaces to the existing boot
context before execution. Optical media is published on the existing
boot device handle 2; the disk is handle 4. The trusted EFI fixture
resolves each with HandleProtocol, calls ReadBlocks through the guest
ABI, and checks bytes from distinct synthetic backing devices.
No physical disk, hotplug, writes, PCI storage driver, or arbitrary
OS boot. Caller owns stable media and bounce storage. Failed binding
requires discarding the context. CI must establish execution.
