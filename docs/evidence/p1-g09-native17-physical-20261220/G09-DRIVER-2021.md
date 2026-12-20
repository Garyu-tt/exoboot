# G09 first guest prompt and VirtIO GPU on Switch Lite

At 20:21:48.252701 UTC on 20 December 2026 the [Native17 diagnostic](G09-START-1930.md)
had one real guest prompt following both the P1GPU driver pass and end.
The guest kernel attached virtio_gpu to virtio1. The [reader](G09-PROOFS.md)
accepted card0, renderD128 and the first 1280×720 mode. The same read-only
G02 fixture and the same running host were retained.

## Boot events

The first occurrence in guest time avoids counting the later dmesg copy.

| Guest seconds | Observation |
| ---: | --- |
| 72.186783 and 72.231770 | MMIO block and GPU regions, IRQs 5 and 9 |
| 97.914735 | Freed 8,808 KiB of initrd memory |
| 151.849576 | Watchdog soft lockup of 26 seconds, note_page+0x11 |
| 171.024795 | First W+X check passed |
| 195.849817 | Watchdog soft lockup of 23 seconds, note_page+0x32c |
| 204.856133 | Second W+X check passed |
| 204.869812 | Kernel started /init |
| 214.586395 through 214.625528 | VirGL advertised, one scanout, cap sets 1 and 2, no blob or host-visible feature |
| 214.688802 | Initialized virtio_gpu for virtio-mmio.1 minor 0 |
| 216.692783 and 218.350883 | 160×45 text console and virtio_gpudrmfb fb0 |

The module digest check and both insertions returned zero. At 20:20:36
the service reported bound=1, card=1, advertised-virgl=1 and render-node=1.
The initial W+X checks eventually returned despite both watchdog reports.
No change to the guest was needed. Nothing in these observations qualifies
an application, the physical panel transform or accelerated rendering.

## Independent non-atomic prefixes

| UTC | Serial bytes | Snapshot SHA-256 |
| --- | ---: | --- |
| 19:32:18.056778 | 7,807 | `e44f9dcbcc93577271e42ab0b54b58b43f4e766f3ce72e58fcb8d492c018b3a9` |
| 19:44:59.439212 | 14,624 | `5fc7c70868962c997dfc13853ed9bf5f1682556fb0f5a93246668c98d10f527e` |
| 19:55:00.916388 | 17,547 | `5d3217adefdf8829521bdc73e73b1109d1dc86b526e36fd79cb4ce3b8191f7de` |
| 20:12:00.783034 | 22,814 | `0586d67a5dc8de4621121282ad88e6c1635a6088b77f064c66fbc2cf72c5a957` |
| 20:16:51.196254 | 26,048 | `89e76bf27443ae4757b83c5e7eebca9a477eabec7445025e8a6526399f8855a1` |
| 20:20:36.014681 | 27,682 | `04fc364514e6b1a1bb1ff0986eb7f8f5d8ef93c3900c50b18e6f6fbca065d44f` |
| 20:21:48.252701 | 54,856 | `55256843b5dd4db2afab3bb2f0872324c7e3a2d39f780752741369cb8438ebc1` |

The index of the seven snapshot and request digests has SHA-256
`35bdb59cd2cbbe5bf1d844f8c1756ce7e3c7839d8007409b6439ee3436304fc4`.
The first six request lists covered 150 exchanges checked at this point.
The [prompt](G09-PROOFS.md) configuration hashes to
`602fb2bd48e40489fe3f6fda70a714f9f7aca2c6b5c8ecf7a6fed64f19c446d8`.

The seventh prefix had a serial digest of
`b8537d911c443172682981cf18f3f1705086e63bf8e7b3ea14cc1bdd59ee0b92`.
Its 1,241,913-byte runner log hashes to
`5d5262d7d558b97fd1129a2172848ba90b4fad5c044bf4cecc71dc8dff305ad5`.
The last of 272 complete pairs showed 2,177,021,324 instructions,
270,731 calls and 3,057,446,541,438 elapsed nanoseconds. Frame 45 had
matching producer and consumer, 43 resource frames and two clears.

The immediate live check matched boot, process, parent, start tick, command
line, serial length and SHA-256 again. Producer and consumer were at 91.
The input endpoints belonged to the runner and supervisor alone. A single
readiness delivery at 20:22:27 UTC on the observer clock returned status
zero with stable identity. That is a delivery record. Guest execution
requires new evidence after the recorded prompt.
