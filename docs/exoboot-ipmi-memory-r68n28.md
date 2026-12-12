# R68n28 - bounded Mbed TLS memory port

Baseline 9e6ef833. Reuse pinned Mbed TLS 3.6.8 platform allocator
macros and platform_zeroize. BDK heap has unchecked calloc size
multiplication and no explicit heap-end bound; no modifications
to the general heap. Instead, use exact typed SHA256 context and
128-byte HMAC pad objects for the two allocation shapes of the
minimal pinned MD/PKCS5 configuration. Exclusive synchronous
scope, no general allocator, not thread-safe. Reject unexpected
allocation shapes, duplicate allocations, invalid frees and
leaks. Wipe on free and scope exit. Wrapper publishes derived
output only after successful library operation and clean scope
exit. No other Mbed TLS consumers permitted in this scope.

40 memory scenarios plus 220 existing verifier cases per
x86-64, AArch64/QEMU and ASan/UBSan: repeated allocation and
release, zeroization, overflow-shaped request, invalid and
duplicate free, leak, occupied SHA and HMAC slots with real
library allocation failure. OpenSSL regression 220 cases and
random salt round trips pass. 25 visual/source and 34 route
tests pass; 239 MEAPI tests (233 pass, six skipped).
Existing pinned-source CI test script exercises new port.

Six objects compiled for ARMv4T devkitARM -O2 freestanding.
Relocatable aggregate: 8070 text bytes, 248 BSS bytes.
Only memcpy, memset and strcmp unresolved. No general heap
dependencies remain in aggregate. Not a linked Nyx image or
target RAM/stack measurement. No actual secret or firmware
binding; does not guarantee erase of stack/register copies.
Next: independent entropy-provider qualification and target
resource measurements. SE audit found unbounded OP_DONE wait;
no hardware SE modification or operation performed. No console
contact, installation or activation.
