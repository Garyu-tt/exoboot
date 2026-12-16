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
and READ(10).  The disk uses the guest buffer filled by ATAPI READ(10)
directly as the source for WRITE DMA EXT.  Sectors 64–67 hold the deterministic
marker and sectors 68–71 hold the primary volume descriptor from ISO block 16.
The writer verifies both after FLUSH, stops the device, detaches both media
and closes the files.  Reopening the disk exercises TEST UNIT READY and
REQUEST SENSE on the empty optical drive before reading the disk again.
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

## Fresh-process persistence check

After compiling the bridge with the workflow's source list, run

```sh
python3 tests/exoboot_skrillex_ahci_persistence.py fixture.iso new.raw ./bridge
python3 tests/exoboot_skrillex_ahci_persistence.py fixture.iso new-arm.raw ./bridge-arm --native
```

The runner exclusively creates a new 64 MiB regular file and preserves it
for comparison. Use a small ISO 9660 fixture with a primary volume descriptor
at block 16. The runner hashes a private read-only copy before and after the
writer and removes that copy before starting a new process. The new process
receives only `--readback`, the disk path and the optional `native` mode.
Its stdout contains 4096 bytes from guest DMA. The runner compares them
with the marker and original ISO block, checks all remaining disk bytes
for unexpected writes and verifies that the reader left the disk unchanged.
It then flips the final payload byte in a separate copy and requires that
change to survive another guest read, including under native translation.
The fixture is a persistence probe and contains no bootable installation.

This regression does **not** prove a firmware handoff, interrupt delivery,
Linux/libata compatibility, Ubuntu boot or operation on Nintendo Switch.
Production still needs a versioned declarative media descriptor, Skrillex-
owned storage lifetime after Exoboot calls `sd_end()`, a licensed interrupt
route and a physical AArch64 guest-memory allocation large enough for the
installer.
