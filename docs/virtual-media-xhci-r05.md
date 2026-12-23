# Virtual USB controller R05: isolated register model

Introduces a test-only PCI type-0 xHCI class identity, 16 KiB BAR0 sizing
and memory-space gate, capability register layout, halted operational
state, and two independent high-speed USB2 port models. Supports model
link changes, power, synchronous reset and selected write-one-to-clear
change flags. Unsupported operations are rejected; Run/Stop=1, doorbells
and runtime registers cannot pretend to work.

This is deliberately not published into the guest PCI bus and is not a
compliant controller. Provider link presence is separate from removable
media insertion. Next gates: command ring, event ring and safe guest RAM
access, device/endpoint contexts, USB descriptors and transfers, IRQ and
BOT binding, then real driver enumeration. No physical PCI access, no
host USB passthrough, no NAND/SD changes, no Horizon support.

Host regression registered in existing virtual-media CI. No hardware
qualification or Windows/Linux enumeration claimed.
