# x86 PCI configuration ports R15 (#9)
Synthetic CF8/CFC configuration mechanism #1 for one explicit bus/device/
function. Supports aligned 8/16/32-bit configuration data access, absent
functions return all ones and ignore writes, disabled configuration is
inert, address register masks reserved bits. Routes into existing PCI
type-0 configuration and BAR sizing logic. No actual I/O port execution,
host PCI passthrough, bridge, ECAM or guest runtime registration.
The runtime must reserve PCI BDF and MMIO addresses and trap accesses.
Host tests exercise enumeration, command enable and BAR probe.
