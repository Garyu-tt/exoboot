# R68n27 - portable Mbed TLS IPMI KDF candidate

Baseline 26456462. Reuse Mbed TLS 3.6.8, pinned upstream commit
82e69999f91126589a28b70dd75b69fbcabe2711 (tag mbedtls-3.6.8).
https://github.com/Mbed-TLS/mbedtls/tree/82e69999f91126589a28b70dd75b69fbcabe2711
Upstream files used carry Apache-2.0 OR GPL-2.0-or-later notices.
No vendored upstream files or modified upstream cryptography.
Minimal MD, SHA256 and PKCS5 configuration, wrapper around
mbedtls_pkcs5_pbkdf2_hmac_ext. Fixed verifier parameters and
atomic output on provider success; wipe temporary output.
Explicit pinned-source test script and separate CI job.
The RNG stays a separate provider contract; no real credentials.

220 enumerated verifier cases with actual Mbed TLS PBKDF2 on
x86-64, AArch64/QEMU and x86 ASan/UBSan. Same hashlib-derived
known vector as R68n26. OpenSSL regression 220 cases and random
salt round trips pass. MEAPI 239 tests (233 pass, six skipped).
Five upstream modules cross-compiled with devkitARM ARMv4T,
freestanding, -O2, function/data sections; relocatable aggregate
7426 text bytes, 4 BSS bytes. Not linked into Nyx. Unresolved
calloc, free, memcpy, memset, strcmp need a reviewed platform
port; object size is not firmware growth or runtime RAM usage.

BDK audit: se_sha_hash_256_oneshot and se_rng_pseudo already
exist. RNG uses entropy source and DRBG with reseed interval
4096; shared SE DMA descriptors and _se_op_wait's initial
unbounded OP_DONE loop require ownership, bounded completion,
entropy validation and recovery qualification before use.
600000 PBKDF2 iterations must be measured on target; avoid
unreviewed per-hash SE dispatch or changes to shared SE.
No SE hardware operation, driver modification or entropy
qualification. No target execution, firmware build, activation,
storage or listener. Next: reviewed allocator port and offline
entropy-provider contract, then target resource qualification.
