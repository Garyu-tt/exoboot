# G09 confirmed dispatch of the original Xorg supervisor

On 20 December 2026 the physical Switch Lite guest acknowledged the start
request and returned to the expected guest shell prompt. The response
explicitly reported `ready=false` and `frame_claimed=false`. This prefix
ends before the first status query. Xorg readiness, client authentication,
window content, physical orientation, KDE and guest 3D remain open.

| UTC | Event |
| --- | --- |
| 21:00:50 | [Xorg help exit 0 and readiness complete](G09-READINESS-2100.md) |
| 21:01:33 | Setup delivered once following the live process, argument, FIFO and prefix checks |
| 21:03:48 | Verified setup echo, G09_XORG_SEALED and another prompt at 67,895 bytes |
| 21:04:25 | Start delivered once after a fresh owner and serial check |
| 21:07:50 | Verified the six manifest responses at 68,732 bytes |
| 21:37:50 | Verified the matching G02_XORG_START_DISPATCHED record and prompt at 68,911 bytes |

Times identify transport receipts or retained observations. The diagnostic
initramfs keeps the existing G02 marker names. The three
[host metadata reads](../p1-hoag-bridge-20261220/README.md)
between the last two observations did not deliver guest input.

## Physical measurements through dispatch

All 16 retained, nonoverlapping observation windows passed the timeline
check with unchanged prior log prefixes. The separate index checked
375 HTTP records from earlier windows against this prefix. Two growth
observations during reads were checked against later bytes.

The 576 complete counter pairs ended at 4,610,275,623 retired instructions
and 571,694 calls in 7,620,565,980,166 ns. The cumulative average was
604,978 instructions per second across mixed phases. Of 1,988,550,461
cache lookups, 741,995,295 missed (37.31%). PC mismatches accounted for
732,641,969 misses (98.74%). There were 751,196,390 emitter calls.

Across 255 samples the peak recorded process high water mark was
205,188 KiB, minimum general headroom 1,786,284 KiB, and maximum sample gap
30.01 seconds. The presenter logged an import of resource 2 at 1280×720.
Producer and consumer both reached 1,564 with 1,562 resource frames,
two clears, zero cursor frames and no readback. A guest window cannot
be identified by the number of flushes.

| Retained input | SHA-256 |
| --- | --- |
| Setup observation | `34f03ff53ec67ea2ef44c2f4110e3299d798b82a01b8f16f3ffe45d8cc234c83` |
| Manifest observation | `2b2673637e2be85a36c778013f73565f9213a438c4b48fd768db765c9ef2441e` |
| Manifest configuration | `8b9d5518123a78c4083fa78791f8f120cab57bda2bfff840e5188bf89e6fab9e` |
| Dispatch observation | `571572c4f474a7acc581c8c7c336d5df889c75200b423490b2bb8c2f6282fc12` |
| Dispatch requests | `77e5a17f1714d72b3ceaa4759eae4efc695e94a63f2f220f3d7de2c5025a34c0` |
| Serial prefix | `df00679bada32649b8a9cc55c69b3ab42e8d5fee78f4ccd2c8da8150bf4ad770` |
| Runner prefix, 3,527,121 bytes | `fdb5d93cd265bb0260ad7e5d7293fbfdaa2850d2f34855ce2cb97fced0a56bca` |
| Ordered local index, 16 observations | `7a02a28252283bc5ae32b34173ce95c8bf5c1a7836bfc3310f7ce959a7a06f2a` |
| Timeline chain | `0d6cdb46f0d1b3a108ecd32e146acd395d7a879947dcf0c6e5957be701560a3b` |
