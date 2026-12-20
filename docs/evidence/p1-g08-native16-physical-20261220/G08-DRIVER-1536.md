# Native16 on Switch Lite reached the VirtIO GPU prompt

The [G08 run](G08-START-1442.md) reached the first guest prompt at the
15:36:17.411192 UTC observation on 20 December 2026. The original guest
kernel reported a driver bound to virtio1, card0 and renderD128.
Virtual-1 advertised 1280×720. The unchanged P1GPU checks completed
before the first delivery. This is a driver and boot result.

## First occurrences on the guest kernel clock

The diagnostic subsequently prints a copy of the kernel messages.

| Guest seconds | Event |
| ---: | --- |
| 72.115950 and 72.219242 | MMIO block and graphics regions on IRQ 5 and IRQ 9 |
| 151.859387 | Watchdog soft lockup for 26 seconds, effective_prot during the kernel table walk |
| 171.857639 | First W+X test passed |
| 199.860022 | Watchdog soft lockup for 26 seconds, __x86_indirect_thunk_r8 during the user table walk |
| 206.048980 | Second W+X test passed |
| 206.062684 | Kernel started /init |
| 215.876588 | DRM advertised VirGL, one scanout and two capability sets in the following records |
| 215.909399 and 215.915625 | IDs 1 and 2, maximum versions 1 and 2, maximum sizes 308 and 1,408 bytes |
| 215.977668 | DRM initialized virtio_gpu on virtio-mmio.1 minor 0 |
| 217.996650 | Console changed to a 160 by 45 colour framebuffer |
| 219.672618 | fb0 reported virtio_gpudrmfb |

The module digest check and both module insertions exited with zero.
The P1GPU driver pass and end were present in a 54,418-byte prefix
at 15:36:05 UTC. The prompt was still absent at that cut. The
[reader](G08-PROOFS.md) then accepted 54,442 bytes with one first
prompt and the terminal query. Its 274 complete counter pairs ended at
2,193,047,228 retired instructions, 272,728 calls and 3,194,487,006,021 ns.

## Retained evidence

| Item | SHA-256 |
| --- | --- |
| proof-20261220T153617.411192Z snapshot | `24021839801dcdc7aa875f4b1d89f2973d7daa61970be7eed8d2e1c1161e9f41` |
| Corresponding requests | `42e8ab2878042c8bf0e9fb9a3e5d3db47f3eb5b3cecea02154381596b0b53deb` |
| Serial prefix | `2a339e4ab4767be281a3a25bf74f68ab55776ff86c6cc54be6beff6e3f9629ab` |
| Runner prefix, 1,268,880 bytes | `ed31a7a01f8bc5b3c3c9cec9e7afdfeac001e37ac93cc01c8a2f282cd6f46612` |
| Prompt configuration | `e774e1d276d25fc71afaaf3dbc0f3cc1c00ebed71fdcad15f33d0b81fb868744` |

The runner cut ended at presenter frame 60 with matching producer and
consumer, 58 resource frames and two clears. A subsequent live check
confirmed the serial length and digest, runner and supervisor, start tick,
argument bytes, the supervisor's FIFO keeper and the sole reader. It
observed producer and consumer 94. The snapshots are non-atomic.

The exclusive transport recorded one readiness delivery at 15:36:53 UTC
on the observer clock. The sender returned status zero with stable
identity. This records delivery only. The guest response requires its
own evidence. No X server, application, captured frame, physical panel
orientation or accelerated guest rendering is established by this cut.
