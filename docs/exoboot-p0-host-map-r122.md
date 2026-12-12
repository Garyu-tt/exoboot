# R122 - OS-backed diagnostic image mapping

Exercise R121 preparation against the real R115 linked AArch64 ELF,
using actual host virtual-memory APIs rather than simulated permissions.
Reserve a private arena, copy compact backing regions to their relative
virtual offsets, then set code RX, constants R, and workspace/stack RW.
Generated-code pages stay RW/NX until a separate generation step.
Guard and image gaps remain inaccessible. No machine code is executed.
The arena address need not equal the ELF linked address; this test is
not a relocator or an executable loader.

Local Windows/Cygwin test PASS: 13 VirtualQuery protection checks,
including both ends of each region and the first gap page. Cygwin POSIX
page size reports 65536; use native Windows 4096-byte protection pages
instead. Linux implementation uses mmap/mprotect and disposable child
processes to probe read/write permission; added to existing A57 callable
CI, but that branch of the test has not been run locally.

No firmware installation, physical RAM reservation, target MMU register
writes, execution or bypass of previously blocked deployment. Host
virtual mapping is not evidence of Switch physical execution.
