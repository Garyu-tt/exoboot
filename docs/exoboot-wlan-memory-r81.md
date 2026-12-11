# R81 - scoped supplicant memory arena

Parent 8396c221. BDK global heap has no bounded capacity contract
or realloc API. Do not modify its global semantics. Instead accept
an independently reserved aligned private region, max 256 KiB,
128 live allocation slots, external metadata, bounded first-fit.
Zero newly allocated blocks; wipe complete aligned spans on free,
truncated data on shrink, old storage on realloc move, and entire
region on retirement. Realloc failure preserves original allocation.
Invalid or duplicate free faults the scope, but valid outstanding
allocations can still be retired. End requires external confirmation
that all callbacks have retired; outstanding allocations cause sticky
fault. Pointer reuse ABA is not detectable by this C allocator.
No isolation against arbitrary memory corruption is claimed.

Map upstream os_malloc/os_realloc/os_free/os_strdup and os_zalloc/
os_memdup to the same arena using opt-in compile flags. No global
malloc override. In the ARM lab, use a static 64 KiB aligned region
instead of newlib _sbrk_r. Assert nonzero peak, bounded usage,
complete retirement and zeroed arena. The existing BDK heap
itself is unchanged; production reservation and lifetime owner
remain to be wired. Not a claim of a wholly libc-free ELF.

1158 allocator cases each native x86-64, AArch64/QEMU and
ASan/UBSan (3474 runs). Four upstream WPA2 scenarios x five
runs on ARMv4T ELF/QEMU ARM926 PASS; three vector checks PASS.
No hardware entropy, actual key installation or real radio.
No production Nyx caller, build, deployment or device contact.
