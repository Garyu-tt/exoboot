# Complete native runtime with verified compressed block storage

This is the actual full ARM64 NVIDIA-presenter build from Skrillex source
`0b1b649646da9191bdf2c2de7f8fe2d292a6abc6`, tree
`9feb4acf8ff2d063fc7d2e67a98eb7ad43743a7b`. The source includes the opt-in fault
code fingerprint, indexed read-only Zstd base, bounded COW, early boot-input
release and previously qualified direct native cache optimization.

The final build-v2 completed with all 68 command gates returning their expected
codes. Its independent negative/I/O-failure suite passed 68/68 cases. Full
production C decoding again reproduced the original 3-GiB disk SHA256. Native
fingerprint, prefix/SMC, VirtIO compressed transport, RO/COW CLI and all earlier
dependency/presenter gates are retained. The final script SHA256 is
`08ac7c693dae9cefb1b8e4b9ac23c9e3670726409e4253b2faf5899ee34566c0`.

The first attempt is preserved: its FIFO refusal fixture could not create a
FIFO on Windows `/mnt/c` and failed before entering the backend. The final
builder puts these Unix fixtures in a private Linux temporary directory and
exports their result. No test was skipped or weakened.

| Artifact | Bytes | SHA256 |
|---|---:|---|
| Complete addon | 4374137 | `04701500a199ebd7a7f7ff798f54b968b1b6bde1bc69fc87b1905cda5d19e465` |
| `bin/linux_direct16` | 523488 | `aaea0e278d9a0051f34393722477a5fe429474f16373927cddeb060a650786c7` |
| `MANIFEST.json` | 144498 | `d6f13b29383a82311cf28ef152b71cbc96c8277c99e41f4d9e52524e62fdb372` |
| `qualification.json` | 550847 | `5daccf348c2b620ac4a6218cba7a24372359bd7aeef00fdd89b54857d9cf394c` |

The qualification JSON embeds 196 original records with byte counts and
hashes. Each exported record was rechecked after transport. The runtime package
contains its self-contained source bundle; the earlier runtime remains intact.
Read `bundle-receipt.json` for the precise laptop location.

This packet qualifies the build and its components. A physical full-guest boot,
KDE, graphics output and hardware acceleration each require their own later
run evidence. No physical success is inferred from these hosted controls.
