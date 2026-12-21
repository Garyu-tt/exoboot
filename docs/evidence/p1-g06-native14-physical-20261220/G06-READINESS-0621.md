# G06 original Xorg help on the physical Switch Lite

On 2026-12-20 UTC the same installed1280 diagnostic runner continued
from [the verified driver prompt](G06-DRIVER-0542.md). Serial delivery
0077 occurred once. The guest record, independently of the sender,
contained the correct command echo, four successful diagnostic file
checks, the run-specific readiness start, all six device rows and a
connected 1280x720 Virtual-1 output. The original vda ext4 root mounted
read-only without a journal at guest time 289.217833.

The 05:57:49.477423 pre-help snapshot passed the started-only check at
2,641,216,511 instructions and 328,329 calls over 330 complete samples.
All six recorded original file lengths and digests matched the offline
reference in order. These cover Xorg, modesetting, glamoregl, xmessage,
xdpyinfo and xauth. At 06:20:07 a separate snapshot had the Xorg help
status, with no returning prompt yet. No input was sent at that point.

## Complete response at 06:21:26.648549 UTC

The original Xorg help process exited with status 0 under the 60 guest
second limit. Standard output was empty. Standard error was 6,666 bytes
with SHA-256 `0efe03b4ce1d1a9c30cee92d07b8c86426b88d3fcb52abeb7ad75423f8a8997b`.
The guest then reported completion with server and frame claims false,
the original root still read-only and a second genuine prompt.

The offline verifier reopened both previous checkpoints and checked
the original log prefixes, owner binding, stream contents and order.
426 complete runtime samples reached 3,409,585,441 instructions and
423,294 calls in 5,433,960,960,115 ns without an accounting fault.
The last presenter row in this snapshot recorded 827 producer and
consumer frames, 825 resource frames, two clears and zero readbacks.
They only describe console presentation.

| Private record | SHA-256 |
| --- | --- |
| Started snapshot | `8864c602eaa8b5fd2098c30bfd8862675fbf552afe53f8282de579487caaa204` |
| Completed snapshot | `9eb4b3668ee46b1a064b7074e7d89132e9176e7f5a7be93f264ee06119b3cf26` |
| Guest serial, 66,684 bytes | `989435ff9ba610a1f3c0d08a07c7347480b25d1ac0dfff63acf8eb337a2364d5` |
| Runner log, 2,362,502 bytes | `d4b067414794fa871e798f3938460a079fca397e86d67787126a6595adf90b40` |
| Memory samples, 9,889 bytes | `4b75c017ce6f0abc24046000906ff12d50e372481c770d69166199eb708ac20c` |
| Configuration through readiness | `d06e7276bd9b869b7f25b6307947866a12313574fb2b8c95aab9ccc7d9d6b858` |

Reproduction follows [G06-PROOFS.md](G06-PROOFS.md) with the private
prompt, started and readiness records. The public templates have no
private serial data. The snapshots sample different files sequentially.

## Preparation delivery

Host read 0078 confirmed runner PID 20418, parent 19716, start tick
19505301, the same boot ID and exact argument vector. The guest log
matched all 66,684 bytes by digest and still ended in its prompt.
Only the supervisor and runner held the input FIFO. The only previous
delivery directory was for readiness. Serial transfer 0079 delivered
setup once at 06:23:05 UTC with stable identity and writer status 0.
The setup response requires a separate guest seal and prompt.
No X server readiness, window, guest renderer or desktop is established here.
