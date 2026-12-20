# G08 original Xorg help and verified readiness

The original Ubuntu x86-64 Xorg help invocation returned status **0**
on the physical Switch Lite. The [G08 reader](G08-PROOFS.md) verified
the second prompt in the 16:16:15 UTC snapshot on 20 December 2026.
The guest explicitly reported a read-only root and no running server at
that stage. This evidence does not establish a display, application or
accelerated guest renderer.

## Independent observations

- The [first prompt](G08-DRIVER-1536.md) preceded a single readiness
  delivery. The normalized 785-byte echo matched its expected digest.
  It supplied no proof of execution.
- The guest verified /init, BusyBox and both modules. One matching
  readiness BEGIN was visible at 15:46:55 UTC.
- The 15:51:42 UTC prefix verified six device records, a connected
  card0-Virtual-1 at 1280×720 and the expected 6,291,456-sector
  read-only device. At guest second 289.387517 the kernel reported
  mounting the original EXT4 filesystem on vda read-only without a journal.
- The 16:11:58 UTC prefix had the six original file records in order.
  These were Xorg, modesetting_drv.so, libglamoregl.so, xmessage,
  xdpyinfo and xauth. Checking these files does not imply client execution.
- The 16:15:07 UTC prefix had the exact help streams and zero status.
  Standard output was empty. Standard error was 6,666 bytes with SHA-256
  `0efe03b4ce1d1a9c30cee92d07b8c86426b88d3fcb52abeb7ad75423f8a8997b`.
  Only the subsequent completion and prompt qualified the phase.

## Measured boundaries

| Cut | Complete pairs | Retired | Calls | Producer and consumer |
| --- | ---: | ---: | ---: | ---: |
| First prompt | 274 | 2,193,047,228 | 272,728 | 60 |
| Started with mount | 332 | 2,657,245,859 | 330,180 | 352 |
| Readiness and prompt | 429 | 3,433,633,232 | 425,799 | 753 |

At the last cut, 669,752,513 prefix hits, 306,966,062 full hits and
510,757,651 misses account for all 1,487,476,226 fixed-cache lookups.
There were 504,796,837 PC mismatches. These counters cover the whole guest.
The 751 host resource frames and two clears include console activity.

| Retained input | SHA-256 |
| --- | --- |
| Mount snapshot | `2904a0a7865c0f9f111fee2c1b851e48ff6ba1fe8525b29a408d68b09855aac7` |
| Started configuration | `3a0d913057b118069dddecad7e89464c3dd60fda54aae6c5d3ab3072e433c079` |
| Snapshot with six files | `67ef3ec395e054a648194d8ad0829bab778808fe4882a52df4b05bac55271655` |
| Help status snapshot | `ed26e1723873e0ec367547cf893ef4d2b32c97e36aea20f8c47da4c799814b8c` |
| Complete snapshot | `c2eea2efc30f3c2c54de7be3cbc06dd51cbd52a5e2764071dcd3fa91a78df91d` |
| Complete snapshot request record | `be21441f0874dbfa938055f053affa2e8bfe088e01d8760721898f58fcfc9b53` |
| Serial prefix, 66,574 bytes | `b99c52fe331038b6ba2c907d34746fbf1e30e2dd7efbfcce0523fcfd18782ed0` |
| Runner prefix, 2,405,655 bytes | `65d1c4d582bc4f16fedb68fb0a00062d6a830f6d5e7d16e1b92ca21b7c7709c6` |
| Readiness configuration | `812da3551b10d30396fdf6d3fb74c1cc905e4590675fa8dedc78b54624f6350d` |

Observation 0125 reconfirmed boot, runner, parent, start tick, arguments,
serial digest and length, the empty input FIFO and its two expected
descriptors. Only the prior readiness receipt existed. The sender
recorded one xsetup delivery in 0126 at 16:16:47 UTC with stable identity
and status zero. Its guest response is a separate observation.
