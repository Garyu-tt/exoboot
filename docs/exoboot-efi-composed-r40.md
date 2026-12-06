# Composed EFI integration R40
Depends on #84. The single trusted PE executes the existing filesystem
and interactive routines, then reads actual ISO descriptor LBA16 and
a synthetic system disk sector. All four protocol families coexist
in the same guest RAM, memory map, protocol registry and execution
context. Host checks the file handles, keyboard queue, framebuffer,
disk reads and return status. Both Skrillex reference and AArch64
native (QEMU) modes. Not a Linux boot or a physical Switch test.
Media must be bound first, then filesystem and interactive.
