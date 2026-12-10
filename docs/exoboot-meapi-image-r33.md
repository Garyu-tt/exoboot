# R33 - relocatable AArch64 diagnostic image

The R32 callable diagnostic now links as a self-contained raw image
with a private memset implementation. Its entrypoint is byte zero.
The linker rejects static writable data, GOT, BSS and a text image
over 8192 bytes. The build checks undefined symbols and relocations.

Build:
python tools/build_meapi_probe_image.py --prefix aarch64-none-elf- --out build/meapi-r33

Local devkitA64 GCC 16.1.0 build: 1472 bytes, SHA256
a668f55228c12edb3c227c83080f75d6c24a82b27b28473b7012608a701350d7.
The manifest records the size, entry offset, digest and mailbox
alignment. The build does not sign or provision the image.

The QEMU-user test loaded this exact image with MAP_PRIVATE, then
changed the mapping to RX and called offset zero. Two independent
runs at different virtual addresses completed 256/256 exchanges
with heartbeat deltas 530 and 531, error zero. This is Linux shared
memory and not proof of Tegra physical cache coherence.

Entry ABI: ordinary AAPCS64 function taking the mailbox pointer,
generation, clock callback, clock context and report pointer, returning
zero on success. The trusted caller must provide a valid private stack,
ordered noncacheable mapping, clock and valid report storage. This is
not a standalone reset vector. No changes to CPU power or MMU state,
no raw hardware launch, no active firmware or SD mutation. The existing
R29 firmware remains unchanged. Next: qualify a BPMP shared-memory
mapping and supervised hardware caller before deploying the diagnostic.
