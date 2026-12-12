# R38 - compressed screenshot transport

Reuse bundled BDK LZ4 with independent 64 KiB blocks, each carrying
little-endian raw/stored lengths. Blocks that do not compress use raw
bytes. If total packed length is not smaller or allocation fails, the
original raw frame remains available. MS_CAPTURE_LZ4 0x103 reports
the actual byte count; MS_CAPTURE 0x102 remains compatible.
Python bounded decoder validates exact block lengths and offsets.
Whole-frame snapshot and compression are currently synchronous; no
delta frames, continuous video, or guest OS support yet.

Validation: bundled LZ4 host roundtrip with platform heap shim,
C/Python interoperability, incompressible fallback, malformed frames,
200 simulated link sessions, 198005 broker checks, raw screen tests,
admin tests, route/geometry checks, ARM build. Synthetic patterned
3686400-byte frame compressed to 35673 bytes.

Physical R37 reported healthy before upload. R38 candidate (517301 bytes)
was staged through authenticated USB in 27.0809648s, SHA256
c2b17da3a1eed807ba5fd7b8d95433ca55f048991dde6b1649c50f474b29d3b9.
Activation/reload tool call was blocked; no activation confirmed.
Do not assume R38 is running. Physical LZ4 capture not yet tested.
