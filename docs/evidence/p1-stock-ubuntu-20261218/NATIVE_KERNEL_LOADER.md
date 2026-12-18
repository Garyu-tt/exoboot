# Original kernel ELF control and optional native loader

The unchanged stock Ubuntu kernel contains a Zstd-compressed original ELF64.
Native decompression reproduces that ELF without modifying a kernel byte.
This permits a separately qualified bootloader optimization; it does not
repair, hide or bypass a previously observed decompressor CPU fault. The
normal compressed-entry run reached the instruction bound without such a fault,
and its complete evidence remains in `stock-cold-3.2b-bound`.

| Original input or derived bytes | Size | SHA-256 |
| --- | ---: | --- |
| Ubuntu `vmlinuz-6.8.0-151-generic` | 15128968 | `fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be` |
| Header-declared payload at file offset 21196 | 14891027 | `2796fd00258cb50d4c5c29dcec6d74f5a856fa76e81be9bbfef51d182e3fc350` |
| Original uncompressed ELF64 | 66692624 | `f883f62f6ac4bc06f4e295f74f16fccf10eece84c249aee772b4297a70ddf390` |

The payload is exactly one 14891023-byte Zstd frame followed by the four-byte
Linux output-size trailer. Existing native libzstd 1.5.7 produced the ELF in
0.160847 seconds on the hosted x86-64 machine. This is a decompression
measurement, not an ARM64 or complete-boot timing claim. The existing native
library is 825336 bytes, SHA-256
`2b6086dc619ad12d716a5a6a6cec162b7ff9a71bd772b1d07b51751c503afefd`.
The public headers were verified byte-for-byte against original upstream
v1.5.7 over HTTPS; no package ownership metadata is inferred for the executor.

## Independent QEMU original-ELF control

`original-elf-qemu-control` contains the exact extraction receipt, all ELF
program headers/notes, QEMU launcher, started/result receipts and raw logs.
QEMU boots the exact original ELF through its standard PVH note, at physical
entry `0x01000000`. The ELF's normal physical entry is separately
`0x01000090`. These protocols are not conflated.

The unchanged Alpine03 diagnostic initrd reaches all release/uname/APK/offline
database markers and its original dynamic shell. The stock kernel reports that
its W+X page audit passed. The supervisor stops only the owned QEMU after
completion in 7.045354 seconds; QEMU returns zero. This is a conventional
software control, not Skrillex, physical execution or matching-Ubuntu desktop
acceptance. No guest commands were sent.

Serial is 22162 bytes, SHA-256
`3fd9ffe40321976d643e8dce0eede038fef2b14100cc9a172b5d6a6882d731e3`.
The complete archive `original-elf-qemu-control.tgz` is 12450 bytes, SHA-256
`261a60a79214dba115143befe125b21f7e7ea6438e731d9e67764119ca60e9de`.
Original ELF and evidence remain at
`/srv/mirbi/memory/projects/p1-a6a743/stock-elf64-loader-01`.

## Separate Skrillex implementation and live gate

Skrillex source `02e03f7998de8d60f30e91362af512149d11aa5f`, tree
`9fefbcd032ad1cabdce2a7f17d2cee9ff1999bf4`, introduces the explicit optional
`--native-kernel-zstd` host loader. Its default bzImage path remains unchanged.
The native adapter validates the declared payload and output size, hashes all
three byte sequences, validates every original physical PT_LOAD and uses the
ELF's exact initialized executable entry. It reuses existing long-mode state,
identity mappings, E820, GDT and boot_params/RSI. Fixed original addresses require
explicit `nokaslr`; relocation or guessed entry offsets are not supported.

The portable loader, real CLI synthetic witnesses, unchanged default CLI and
ASan/UBSan checks pass locally. The independent clean VM build and tests pass
with the same executable bytes: 300888-byte optional runner SHA-256
`e3fc8beb209236037637e44445e5059118aeda2b5ac0dda6cf1a1edf18f399a6`.
This source is based on the separately identified `0dbfcf2` CPU runtime; it is
not presented as an otherwise identical performance comparison to cold12c.

`native-loader-build` retains the exact clean-source VM build recipe, all step
stdout/stderr, artifact hashes and original upstream-header provenance. Its
4798-byte archive has SHA-256
`3854a27472575217838f0f46c228cc05cd1a4b0d886e625ba5bddb4a6718f526`.
The recorded dependency provenance explicitly withdraws an earlier unverified
local package-version inference; the verified facts are the actual library
bytes/version and byte-identical upstream headers.

A single actual reference run, `reference-native-loader-01`, now uses the
unchanged stock kernel and unchanged Alpine03 image, explicit optional loader,
1536 MiB, 5400 seconds, 3.2 billion retirements and 440000 calls. The source,
binary and guest inputs are asserted before launch. Its loader attestation
reports the exact hashes above and all four original segment loads. At the
time this packet is saved, the ordinary Linux banner and memory initialization
have appeared, with no loader fault; `/init` completion is still pending.
The ongoing result must be qualified separately after it finishes.
