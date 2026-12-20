# G08 physical guest acknowledged Xorg startup

The supervisor on the physical Switch Lite accepted a single Xorg
start request after the [verified help result](G08-READINESS-1616.md).
The guest reported `ready=false frame_claimed=false` and returned the
expected shell prompt. No status request, client or frame capture was
part of this prefix.

## Observations on 20 December 2026 UTC

| Time | Recorded event |
| --- | --- |
| 16:16:47 | Single xsetup delivery 0126 |
| 16:19:05 | Verified setup echo, G08_XORG_SEALED and fresh prompt in 67,441 bytes |
| 16:19:22 | Read 0127 independently confirmed boot, process, start tick, arguments, serial digest, two prior delivery records and the FIFO owners |
| 16:19:33 | One xorg-start delivery 0128 with stable identity |
| 16:21:42 | Exact echo verified, 68,116 bytes, no manifest responses yet |
| 16:23:01 | Six matching manifest responses, 162 new bytes, no dispatch yet |
| 16:54:55 | Matching G02_XORG_START_DISPATCHED and prompt in 68,457 bytes |

Times identify transport receipts or observer samples. Guest operations
can precede the observation. The unchanged diagnostic uses G02 markers.

The [reader](G08-PROOFS.md) verified the prompt, started, readiness and
manifest anchors. All 46 observations through dispatch had increasing
nonoverlapping observation windows. Each serial, runner and memory log
retained the complete prior prefix. Reads are non-atomic. The SHA-256
of the ordered snapshot digest strings was
`1f9759cde8e33c3d4033662728d45a6b47fdcf9cf2383408dfbf857698bf4f28`.

## Measurements at dispatch

The 576 complete counter pairs ended at 4,610,224,234 retired instructions,
571,006 calls and 7,909,335,472,348 ns. The cache recorded 1,989,846,337
lookups, 749,769,628 misses, 740,415,374 PC mismatches and 758,969,640
emitter calls. The 264 memory samples gave a peak recorded process high
water mark of 205,484 KiB, minimum general headroom of 1,804,876 KiB
and maximum sample gap of 30.01 seconds. These are sampled values.

The presenter had one resource import at 1280×720. Producer and consumer
both reached 1,442 including 1,440 resource frames and two clears.
No conclusion about guest application pixels follows from this activity.

| Retained input | SHA-256 |
| --- | --- |
| Setup snapshot | `a641c3e6c018f71b61240a5200d61ebf9460bdc9757f233ff86fc3307d5cc699` |
| Manifest snapshot | `0eb3ceae0158b72fbc351d34e9c9802ae97961cfd36a131b4f3d8b999f4aefb2` |
| Manifests configuration | `eab49fe017da608caf68c01f85f18678644eb6ed88764e3d903549209a06f1c7` |
| Dispatch snapshot | `b22932aa0b7b2038660e32336cd697f0854c96dd67827081e5fff048727f672d` |
| Dispatch requests | `9d502f10d2acdf00abd7af603fad7ca635a6de78bfffc61ca6e177f86c962734` |
| Serial prefix | `621157f83848b75fcdbce09ac2a5d71dd33ccc9661dab5e83233ae8cb5c669b4` |
| Runner prefix, 3,538,826 bytes | `322f25c922771425e64aa2b7fefa9724709fea684feae43b74aeda22d93d2288` |
| Local index of 46 observation names and digest pairs | `840be761b59ec2122771022f55ef65b09d928964fbbb4f2d60e3f177aa0be66c` |
