# G07 physical Xorg start request on 20 December 2026 UTC

The original diagnostic supervisor accepted a single Xorg start request
on the same physical Switch Lite as the [readiness check](G07-READINESS-1233.md).
The guest reported `ready=false frame_claimed=false` and returned a
fresh prompt. No status request, authenticated X client or capture
occurred in this prefix.

| UTC | Observation |
| --- | --- |
| 12:34:01 | Input 0100 delivered the setup command once |
| 12:36:47 | Exact echo, G07_XORG_SEALED and prompt confirmed in 67,693 bytes |
| 12:37:11 | Inspection 0101 independently matched that prefix, argv, PID, parent, start tick and the two expected handles on an empty FIFO |
| 12:37:23 | Input 0102 delivered the start command once |
| 12:40:33 | All six original and RAM manifest rows verified, no dispatch yet |
| 12:59:01 | The same 68,530 serial bytes and SHA-256 remained, with increasing runtime counters |
| 13:11:57 | Verified G02_XORG_START_DISPATCHED followed by the prompt in the same runner |

The [proof reader](G07-PROOFS.md) checked the original prompt, started,
readiness and manifest anchors. A separate timeline review checked
**45 sequential snapshots** including the above endpoint. Prior serial,
runner and sampled memory records matched the next snapshot byte for
byte up to their recorded lengths. The reads are non-atomic.
The digest of the ordered snapshot hash strings was
`c49c20d1e8a8c85d8c94e279c617fa2f0f414ff3fc35ab6e74de93c46a21b1f9`.

At the last complete pair of 576, the runtime had retired 4,610,263,616
instructions in 571,229 calls, reporting 7,778,993,784,689 elapsed ns.
There were 1,989,814,502 lookups, 749,060,173 misses including 739,707,571
PC mismatches and 758,260,405 emitter calls. No accounting fault was
present. The 260 memory samples showed a peak recorded process high
water mark of 205,464 KiB, minimum MemFree minus CmaFree of 1,824,476 KiB
and maximum sampling gap of 30.01 seconds. This is a sample of one
active diagnostics run. It gives no post-run admission for a stock boot.

The last presenter row in this snapshot had producer and consumer 1,480,
resource 2, 1,478 resource frames, two clears and zero readbacks. This
does not identify the desktop or prove a client frame.

| Private input | SHA-256 |
| --- | --- |
| Setup snapshot | `c82ef8b5636cef17cdba92e9ed5564dfe795740b649ecc832c41f8ac8faceb9e` |
| Manifest snapshot | `5f74147d6b15c84514140756bfbf1d2a7cc12b94509d77bc3e8d73972dd8e12a` |
| Manifest configuration | `725d8e0851ae754bd87016e40d46d42b165f905305845f23694a422a0a4b3064` |
| Dispatch snapshot | `df8ab6f6f29510822ad5fbabff8cf3a834e868357af7414bf5ee372c3528c3e2` |
| 68,709-byte guest log | `711a17a5ab058cdc2c2b8b945c5d7c61c9c52581dbad7ef71aa3368418c8f444` |
| 3,543,453-byte runner log | `5dfe230d259951dc8c8cb250f05c7d165452c3267fc4018a922ff3e32c429dc6` |
