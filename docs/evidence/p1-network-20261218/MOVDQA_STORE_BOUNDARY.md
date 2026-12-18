# Actual aligned SIMD store boundary after native SIGPIPE containment

Unchanged network07 on exact Skrillex source
`76261bf5fa9e77d06c2331fbcda164aa18af7ae2` survives a real native SIGPIPE:
`runner.log` records `net-user host-sigpipe-suppressed boundary=input` after
416 million retired instructions. Real DHCP and DNS pass again. APK reports
a normal TLS error for the first repository and continues to the community
request, where the translator stops at an unsupported `MOVDQA` store.
HTTPS index/package success is not claimed.

The prior host exit -13 and its meaningful closed-socket regression are
documented in `HOST_SIGPIPE.md`. This new run returns translator exit 3 after
485.201641 seconds. It uses the same diagnostic kernel and byte-identical
Alpine06 initramfs; package trust and certificate verification are unchanged.

## Captured instruction and source attribution

The exact stop is RIP `0x7fb4ded5fb28`, 476,756,003 retired instructions and
98,082 calls. Captured bytes begin `66 0f 7f 04 04`, which decode as
`movdqa [rsp+rax], xmm0`. RAX is zero, RSP is `0x7ffea25a6400`, so the actual
destination is 16-byte aligned. XMM0 is all zero. The original first 16 bytes
of the destination are directly captured through RSI=RSP as
`1eb3f77d86cd9dcb922022ae41a90761`; they are not invented test operands.
The complete GPR/XMM/RFLAGS/MXCSR and RSI/RDI memory dump is retained.

The complete 14-byte captured instruction window has one match in the
unmodified original `libcrypto.so.3`: file/virtual offset `0xafb28`, yielding
page-aligned load base `0x7fb4decb0000`. The ELF is 4,997,904 bytes with SHA-256
`562391bace1db9f892b4c99fbba2d682b0035eb0374fe7e90e073c7189297c19`.
The attribution JSON records the executable PT_LOAD mapping and its limit:
guest process maps were not independently captured. The original neighboring
`F3 0F 7F` MOVDQU stores are pinned continuation bytes, not additional observed
stops. The guest source or crypto dispatch is not changed to bypass them.

## Exact retained packet

| Artifact | Bytes | SHA-256 |
| --- | ---: | --- |
| Network runner | 305,920 | `c8e1e0de39f51971fc5008e026beeabe92bfc188eb99b43955e7db1139ad5476` |
| Serial | 9,016 | `40fc4a67639bf6efe1603548ea68ca715413223be73ed9dbbe81f9af876d5b3c` |
| Runner log | 9,389 | `3e383c64f0cd761da535059bf86f5e0a23ea4996062156702185fe382fb29226` |
| Raw evidence archive | 13,560 | `59fa2a2d535dbd4fd971ab5fd4c0db9bc4ff430a60d2f72a33916a8744300daa` |

`network-movdqa-store-evidence.tgz` and `movdqa-store-stop/` contain the
byte-preserved launcher, run receipts, raw logs and exact-source SIGPIPE
candidate build/contracts. The extraction additionally preserves the original
ELF attribution and objdump output. The remote run is
`/srv/mirbi/memory/projects/p1-a6a743/alpine-rootfs-06-network/reference-76261bf-network-07`.
All results are hosted software diagnostics; there is no physical network or
stock Ubuntu desktop acceptance in this packet.
