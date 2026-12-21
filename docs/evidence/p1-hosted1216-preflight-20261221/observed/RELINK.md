# Rebuilding the two changed display objects

The 1,216 MiB and 1,280 MiB integrated GPU counter builds had the
same 15 display object names. Comparing the digests identified two
changed files. The comparison accounted for different build and source
roots and the exclusive installed layout macro. It also checked the
source, header and link inputs against the recorded hashes.

In a separate empty WSL directory, the pinned AArch64 GCC rebuilt
`nvgldemo_main.o` and `nvgldemo_win_egldevice.o`. The latter emitted
unused parameter warnings. Both outputs matched the first 1,216 MiB
build byte for byte. The other 13 objects and the original libraries
were reused. Replacing just the two object paths and the link target
in the expanded recipe reproduced all 668,504 bytes of the executable.

[The receipt](relink.json) identifies the compiler, the three ordered
argument vectors including a trailing NUL per word, and the outputs.
These argument digests include private build paths and depend on the
directory layout. Their contents are omitted. The receipt SHA-256 is
`2ae01dec29ef6cda6ac5f8325341099acd8a51facd2517cb2bbd97bebb3e6e98`.

The test did not execute the linked program or independently rebuild
the other objects, the source bundle or the entire distribution.
The [original local controls](README.md) cover CPU execution separately.
