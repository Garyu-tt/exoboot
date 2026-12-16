# Guest PCI/AHCI bridge regression

`tests/exoboot_skrillex_ahci_bridge.c` closes one integration gap without
changing either production runtime.  It maps the existing Exoboot dual-port
AHCI device directly into `SkrMachine`, uses one shared caller-owned RAM
backing for CPU and controller DMA, and runs real AMD64 guest instructions
through `skr_x64_run_system`.

The guest performs CF8/CFC discovery, validates the AHCI class and fixed BAR,
enables memory space and bus mastering, configures both ports through BAR5,
stores the command-list/FIS/PRDT descriptors in its RAM, and issues polling
commands.  The commands cover ATA IDENTIFY, writable
WRITE DMA EXT, FLUSH and READ DMA EXT plus ATAPI INQUIRY, READ CAPACITY(10)
and READ(10).  The writable file is stopped, flushed, detached and reopened
without the ISO; a marker is read again through the same guest AHCI path.
Unmapped and malformed port cycles, narrow MMIO, BAR relocation and RAM/BAR
overlap are fail-closed regressions.

The workflow pins Skrillex commit
`7a30ba1587046054021b2b48d8fb75b56418392f` and verifies the existing
34-file `GPL-2.0-or-later` closure before linking it with Exoboot's
`GPL-2.0-only` controller.  GPL-3-only Linux-direct, PIC, PIT, UART and PCI
helpers are deliberately excluded.  GCC and Clang sanitizer runs use
disposable regular files; a static AArch64 binary exercises the generated
native runner under QEMU.  The workflow requires the GCC, Clang and AArch64
writable backing files to be byte-identical before recording their hashes.

This regression does **not** prove a firmware handoff, interrupt delivery,
Linux/libata compatibility, Ubuntu boot or operation on Nintendo Switch.
Production still needs a versioned declarative media descriptor, Skrillex-
owned storage lifetime after Exoboot calls `sd_end()`, a licensed interrupt
route and a physical AArch64 guest-memory allocation large enough for the
installer.
