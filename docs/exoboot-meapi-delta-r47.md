# R47 - compressed MEAPI delta blocks

Native only. Opcode 0x105 negotiates DLT2; legacy 0x104 continues to produce DLT1 or keyframes. DLT2 stores ordered 4 KiB block indices, stored lengths, and independently compressed LZ4 or raw bytes. Bounded decoder rejects invalid lengths, indices, missing base and trailing bytes. If compressed delta is too large or compression state is unavailable, use the existing DLT1/raw/keyframe path. R47 viewer selects 0x105 only for firmware revision >=47.

Measured host fixtures (not USB throughput): unchanged frame 8 bytes; two uniform changed blocks 76 bytes vs 8208 DLT1; one incompressible changed block 4112 bytes vs 4108 DLT1. Dense incompressible frames fall back to keyframe. Real bundled LZ4 C encoder/decoder and independent Python decoder reconstructed the same full framebuffer. Host test uses a temporary platform heap/type shim, no changes to bundled LZ4.

Validation: 24 Python MEAPI tests, 20 route tests, C DLT1/DLT2 tests, raw screenshot 7373 chunks, 200 simulated link sessions, full ARM build. Existing warnings remain. No actual Switch deployment, hardware acceptance or measured FPS. R37 activation blocker is unresolved. Safe remains R44. R47 native Nyx 523525 bytes.
