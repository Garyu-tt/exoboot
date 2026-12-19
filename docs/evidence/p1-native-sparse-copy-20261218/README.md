# Original native sparse image copy preparation

The stock desktop image is 3 GiB logically. The accepted RAM host's BusyBox
`dd` does not provide `conv=sparse`, so a dense image copy would waste RAM before
the guest starts. This packet reuses original ARM64 GNU `dd` 8.32 from Ubuntu
Jammy's signed `coreutils` package; no package is installed and no guest source
or filesystem content is patched.

All three cached InRelease signatures and ARM64 package-index hashes were
reverified. Package SHA-256 is
`75b3d90ac8c9ccb7b046b7a21799f7cf434025c54f5633a706853c15742de399`;
the original 67,984-byte `bin/dd` is
`1b0282f89c5e8f4fb766c92b30a5acb01f0782a33c95bd29fc2373061b236993`.
It uses only the already qualified private Jammy libc and loader. Their hashes
are checked against the selected native runtime manifest.

The initial preparation refused the dependency list because it expected only
libc, while this original ELF also lists the ARM64 loader explicitly. That
failure is retained. The corrected recipe verifies both original dependencies.

QEMU Cortex-A57 controls execute the real ARM64 binary and private loader.
All fixture contents and lengths matched exactly, including trailing holes and
a partial last block. On Linux tmpfs the 2,097,169-byte mixed fixture occupied
131,072 bytes; the 1,048,583-byte all-zero fixture occupied zero bytes; a 123-byte
nonzero fixture occupied one 4,096-byte page. These are utility controls, not a
stock desktop boot or a physical sparse-copy result.

The 43-member preparation export is byte-verified. Its compressed archive is
262,425 bytes, SHA-256
`a76f1f12fc6c819536827840aee5986925cd49ca47ea87580dd92e10fcce1651`.
Original package and large cached indices remain on the VM and are pinned by
the retained signed metadata; the extracted utility and copyright are included.

Physical staging and utility controls are recorded separately when observed.
The full desktop image must only be copied into a new RAM file after checking
input hashes, available memory, output bounds, final logical size and full hash.
No SD partition, A slot, or immutable original disk is an output target.

## Physical result and required filesystem

On the same Switch boot as S30, all three original host executable/library
hashes matched and GNU dd 8.32 executed natively. A 1,114,136-byte mixed fixture
with leading and trailing zero regions had identical input/output SHA-256
`c4bd47a113dde4c67f6bc4a9256bb283a5ac447b925728ff0a18f0545c6baecb`.
The first control returned 0 but occupied 1,092 KiB after full reads: `/run` is
`ramfs`, whose observed read behavior defeats the required memory saving.
This first filesystem is unsuitable for the full 3 GiB guest backing image.

A fresh, bounded 8 MiB native tmpfs at `sparse-copy01/tmpfs02` preserved the
same bytes and final length after full hashing/comparison, with only 128
512-byte blocks allocated (64 KiB). No SD mount or guest change was involved.
The physical archive is 45,086 bytes, SHA-256
`d5b080e025c6b96abeaabcbf2bdea81e3c305c01d2d3e1a5610c7f9f0b0fb987`;
all three archived fixture files were independently rechecked locally.
The first archive attempt retained a missing-gzip-in-PATH error; the successful
archive uses the existing BusyBox tar and gzip applets explicitly.

The original stock image was also read, never modified, on the build VM.
Its full 3 GiB hash still matches the accepted delivery. Counting nonzero
64 KiB blocks gives 1,880,293,376 bytes of data pages (4 KiB granularity gives
1,879,728,128). These are capacity estimates, excluding tmpfs metadata and
guest memory, not a physical full-image transfer result. Future staging must
use its own bounded tmpfs and independently check free RAM, output size and
full digest before launch.
