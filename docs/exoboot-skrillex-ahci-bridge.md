# Guest PCI/AHCI bridge regression

`exoboot/core/skrillex_ahci.h` binds the existing Exoboot dual-port AHCI
device to `SkrMachine`. The optional adapter requires Skrillex's machine
header and implementation. The Nyx and bootloader targets do not link it.
`tests/exoboot_skrillex_ahci_bridge.c` exercises the adapter with AMD64
guest instructions through `skr_x64_run_system`.

## Controller lifetime

1. Map CPU RAM, select an explicit DMA subset, and reserve a disjoint
   bounce buffer. Initialize the controller with `exo_dual_device_init`.
2. Before guest execution call `exo_skr_ahci_map`. It checks each DMA
   region against one CPU RAM span, including address, backing pointer,
   length and permissions. Missing RAM, insufficient permissions, different
   backing, BAR collision and a stopped controller leave the map unchanged.
   On failure stop the controller before releasing its resources.
3. For a single PCI function use `exo_skr_ahci_port_io` with the device
   as context. A multi-device machine needs a shared PCI dispatcher.
4. Freeze mappings throughout execution. Stop the CPU and controller,
   discard the mapping table and detach both media before closing files.
   Keep the disk attached on a failed flush and retry before releasing it.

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

## Remaining hardware dependencies

- The V1 trailer in `bootloader/skrillex_handoff.h` carries a machine
  filename. The launcher in `bootloader/main.c` calls `sd_end()`. An A57
  runtime must take ownership of storage, resolve the selected media,
  reopen a dedicated writable RAW and optional read-only ISO and provide
  durable flush. Existing `exoboot/storage/fatfs_raw.h` expects an already
  open, exclusively owned file. Host FILE pointers cannot cross the handoff.
- The fixture uses 64 KiB of guest RAM and a BAR at 1 MiB. The BAR would
  overlap the larger RAM mapping in Skrillex's profile 14. Reserve a new
  aperture outside guest RAM and other devices. Profile 14 is a bounded
  diagnostic with 80 MiB of RAM and a 600,000-instruction budget. Preserve
  that diagnostic and qualify a separate installer memory layout and entry.
- Polling bypasses interrupt delivery. Skrillex's LAPIC accepts fixed edges.
  AHCI needs a level-triggered INTx route with EOI and reassertion. Validate
  Linux PCI enumeration, libata probing, transfer modes, DMA and flush with
  a real kernel. The separate GPL-3.0-or-later VirtIO and Linux-direct
  implementations are outside this build's audited source set.
- Physical acceptance requires a verified recovery path, installation on
  the selected virtual disk and an independent boot without optical media.
  The fixture provides no evidence for these steps.
