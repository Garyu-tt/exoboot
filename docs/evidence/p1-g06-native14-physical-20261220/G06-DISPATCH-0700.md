# G06 physical Xorg start request on 20 December 2026 UTC

The original diagnostic supervisor accepted a single Xorg start request.
The guest explicitly reported `ready=false frame_claimed=false`.
The last observed prefix ends in a fresh guest prompt. No status request
or authenticated client was present at this point.

## Order on the same Switch boot

| UTC | Event |
| --- | --- |
| 06:21:26 | [Completed original Xorg help and returned prompt](G06-READINESS-0621.md) |
| 06:23:05 | Transfer 0079 delivered the setup command once |
| 06:25:47 | Exact setup echo, separate G06_XORG_SEALED and prompt, 67,551 bytes |
| 06:26:02 | 0080 checked the same owner, argv, serial prefix, empty FIFO and two handles |
| 06:26:21 | 0081 delivered the Xorg start input once |
| 06:29:43 | 650-byte input with final LF accounted for, six manifest responses verified |
| 06:49:44 | Still the same 68,388-byte serial prefix, runner counters increasing |
| 07:00:37 | First complete G02_XORG_START_DISPATCHED in the periodic observations |
| 07:00:48 | Request confirmation, complete prompt and exact earlier prefixes verified |

The first local ownership check after 0080 could not open the receiver's
status file. It stopped before even creating the input file. A subsequent
read and audit established that the queue still ended at 0080 and there
was no 0081 command or receipt. The sole transmission of 0081 has a
361-byte host record. The full queue had 47,218 transmitted bytes and
150,095 received bytes. Only one receiver held the serial lock.

## Evidence at the prompt

Eleven sequential non-atomic snapshots were retained from 04:52:08
through 07:00:48. Each preceding serial, runner and memory record matched
the corresponding prefix of the next. The [setup and Xorg checks](G06-PROOFS.md)
used all four anchors. The independent timeline review checked 578
complete progress, runtime and fixed-cache triples without accounting
faults. The four samples with status 12 refer to guest HLT, followed by
further execution. The other periodic status was 6, the completed slice
budget. See Skrillex `include/skrillex/x64_run.h` and
`tools/linux/replay_system.c` at `5cb0883777e67d136f34a49ddf9641c0df5a9669`.

The last triple reached 4,626,181,638 retired instructions, 574,332 calls
and 7,787,230,907,446 elapsed ns. It reported 1,995,900,249 cache lookups,
739,785,302 misses, 730,427,805 PC misses and 748,991,602 emitter calls.
The 261 memory samples had a maximum gap of 30.01 seconds, highest
sampled VmHWM of 199,944 KiB and lowest sampled MemFree less CmaFree
of 1,843,308 KiB. These are historical samples during execution.
Frame 1,708 had producer and consumer 1,708, resource frames 1,706, two
clears and no readback. None of these counts establish an X11 window.

| Private input | SHA-256 |
| --- | --- |
| Setup snapshot | `32864a8146da1a9c49895bcd5240aafc22282f4fdc067ab73ae60d12f1a0e3b3` |
| Setup guest log | `24c256eeb1ca559705468773223adfbba50425fd8af3c639e3e430fd9d415e19` |
| Manifest snapshot | `5a7391272327b5b2fd6106ab2ebf631de364a766df71a0eb04917e9188f52241` |
| Manifest configuration | `9e832cec0e2127f65330c4ae0f439c23aac9f830beb4ac12a9f56ad39a78e618` |
| Dispatch snapshot | `2ec55c9ff7f78dd8c64baf803e4178b9c6e50c6c2413023f941f94524fdf7d2f` |
| Dispatch serial, 68,567 bytes | `7249c30244292d4feded45e9a873e6de3615c412cd2db9dc09279b9ad9c09ede` |
| Dispatch runner, 3,551,375 bytes | `1f2360ee25b21f478fbfecab7f303450617c7ed7b9f14aa9c95fb92fbae9c60a` |
| Dispatch memory, 14,155 bytes | `1c88e390c8867485dda520565f56f509c9a3c92afac4ff6bec62fb6d9b3cc48d` |
| Ordered snapshot digest | `410af92121d654ae7f7c3899f90eb7c531c3aff3cb3cfbc6c7138b095f3afe3e` |

The ordered digest is SHA-256 over the eleven consecutive lowercase
hexadecimal SHA-256 strings for snapshot.json sorted by UTC observation
directory, without separators. No raw X11 credentials or host logs are
included.
