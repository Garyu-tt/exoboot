# Native17 original Xorg help and pre-dispatch file checks

On Switch Lite the original x86-64 Ubuntu Xorg help command returned
**0** during [G09](G09-DRIVER-2021.md) on 20 December 2026.
The second guest prompt was verified at 21:00:50 UTC. The later
setup and start deliveries produced six matching manifest replies.
This prefix ends before the guest supervisor dispatch report. There is
no session, application window, readback or guest 3D claim here.

## What the guest confirmed

* A partial echo at 20:23:15 was inconclusive. The next cut included
  a complete 785-byte normalized echo, four successful file checks
  and exactly one readiness begin. The full pre-help check still lacked
  its device and filesystem rows at that cut. It passed at 20:36:47.
* The original disk reported 6,291,456 sectors, read-only. The guest
  mounted vda as ext4 read-only without a journal at 286.046444 guest
  seconds. The connected card0-Virtual-1 reported 1280×720. The reader
  verified the six device records and checked the file records for Xorg,
  modesetting, libglamoregl, xmessage, xdpyinfo and xauth.
* The help report had empty stdout and 6,666 stderr bytes with digest
  `0efe03b4ce1d1a9c30cee92d07b8c86426b88d3fcb52abeb7ad75423f8a8997b`.
  Completion explicitly reported no server start, frame claim or
  writable original root at this step.
* Setup was delivered once at 21:01:33. The third prompt followed its
  normalized 795-byte echo and the exact G09 seal. The start input
  followed a new live identity, log and FIFO check at 21:04:10. Its
  one delivery completed at 21:04:25. Both deliveries returned status
  zero and a stable identity. The serial increment through manifests was
  837 bytes including terminal line editing and the six replies.

## Retained non-atomic prefixes

| UTC | Milestone | Serial bytes | Snapshot SHA-256 |
| --- | --- | ---: | --- |
| 20:31:50.924236 | Readiness began | 55,878 | `94016b13b94f90d977a4313d51869e3d82fe7f58b282b9bc5762d42142f096c9` |
| 20:36:47.969839 | Devices and read-only mount | 58,825 | `27e0d567f30e919f8f554f2e1412f69125378b4a878990f471b782421912be48` |
| 20:51:35.482635 | Serial still at mount | 58,825 | `8774d98f555997e6c663ae0ff83bf53cbc5a608721feba89a6c3924db806aff6` |
| 20:59:48.865255 | Help exit zero | 66,828 | `aa7c55057bdb4e0e4a1cedbcdb71d79afa8771db02cc524338456c3d2ecde1ec` |
| 21:00:50.142947 | Second prompt | 67,028 | `5dfd08af2cdcf512edad92ac4ec66f0a427761e5e3e3cdbdea47da906d960c1e` |
| 21:03:48.128018 | Setup seal and prompt | 67,895 | `34f03ff53ec67ea2ef44c2f4110e3299d798b82a01b8f16f3ffe45d8cc234c83` |
| 21:07:50.793296 | Six manifest replies | 68,732 | `2b2673637e2be85a36c778013f73565f9213a438c4b48fd768db765c9ef2441e` |

The [sealed reader](G09-PROOFS.md) has these configuration digests.

| Record | SHA-256 |
| --- | --- |
| 02 started | `37c48771e4e52fdf2d9a47e1160f0bed6dd6abc05399c190adc589dd2f13af3b` |
| 03 readiness | `53b4d569a632588a3d5328f156c84941ec8da3967185dbf8145019c3f3b00ed9` |
| 04 manifests | `8b9d5518123a78c4083fa78791f8f120cab57bda2bfff840e5188bf89e6fab9e` |
| Fifteen snapshot and request triples | `ec5183b980ead4c444120584a8f9aebb8cc16365739db68b323d91109141566c` |
| Ordered snapshot digest chain | `f11ba31bcf39608394953721df822a99d78d633a9a45ea7d19b48d29ec2b7273` |
| 68,732-byte serial log | `81a34d9b6a4f3a858a78a0dc93533dd683832526a9580e56e0f85f55d19c1f2f` |
| 2,643,053-byte runner log | `1b61bccaf7f322f2a6768496ac5f448cf0feb2b5e2c9efa36533f0535656e0ae` |

The fifteen bounded prefixes grew consistently. The first fourteen
request lists accounted for 350 exchanges. Two size increases during
transfer were bounded by the later prefixes. The separate timeline
review checked 455 complete counter pairs, 3,641,748,428 retired
instructions, 452,572 calls and 5,811,313,738,981 elapsed nanoseconds.
It counted 554,230,165 misses in 1,584,071,591 lookups, 548,104,560
PC misses and 560,243,255 emitter calls. Between the mount and the next
unchanged serial cut, 504,243,427 instructions retired in 886.985
runner seconds. This is a mixed interval.

Across 195 samples the maximum recorded process VmHWM was 205,188 KiB,
minimum general free memory was 1,787,012 KiB and the longest sample
gap was 30.01 seconds. This process figure includes resident guest pages.
It neither isolates the GPU allocation nor measures desktop headroom.
