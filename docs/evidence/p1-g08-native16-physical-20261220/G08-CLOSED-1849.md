# G08 closed in the X11 client phase on Switch Lite

The Native16 run started at 14:42:49 UTC on 2026-12-20 and ended at
18:49:37 UTC (14,808 seconds). The diagnostic process exited with status 3
and reported unsupported guest instruction status 5. No restart or stop
request was issued. See [the verified terminal record](g08-closure.json)
and the [offline verifier](G08-CLOSURE-CHECK.md).

## Evidence boundary

* The guest reached [Xorg ready](G08-READY-1752.md). Six status replies
  and an authenticated stock xdpyinfo exit of 0 are present. The client
  batch was [dispatched](G08-CLIENT-1837.md). No xmessage execution
  receipt or attributable client frame followed the boundary at 1567.
  Swap 1568 was a clear. No capture request was issued. The unused capture
  path closed without a resource (125). No panel orientation conclusion.
* The host recorded 1,564 resource frames, one cursor frame and three clears.
  All seven contexts closed. There were 3,174 GPU commands, 3,170 fences,
  zero rejections and zero backend failures. The 11,846,123,520 bytes in
  each guest copy direction are cumulative accounting, not unique memory
  or a guest rendering rate. No guest 3D attribution, KDE or FPS claim.
* The sampler recorded 494 points, minimum general memory 1,637,964 KiB,
  peak sampled process HWM 367,216 KiB. Disk writes were zero.
* At 7,996,418,114 retired instructions, RIP 000070a593fe91d4, the next
  15 bytes hashed to af19206f6c0247da3872f1d98d9516a3ffd44628a28b50ff80ebf252c954ec7c.
  One executable match in the unmodified root and diagnostic archive
  inventory points to libXcursor.so.1.0.2, XcursorImageHash +0x64, file
  offset 0x71d4. D2 C0 is ROL AL, CL. The page-aligned load address is
  inferred. The fingerprint alone cannot identify the calling process.

## Independent SHA-256 records

```text
eebd5b6c9db4eeba084c35efc8082ebbe54bc20a27f7de98e08b42230aadb9bb  g08-closure.json
c0c477cd1cd8e9c6aae78055596b35641bf3ed173860573d55e0bfb592f64b2b  prefix-0087.json
4160f8d8a72113132afce003adfe8dff6444061d8dcac6481ae987382037b8a8  closure-pins-01.json
e41d5c93b6088d584c81823519782626a4fcf53470979381a42caa14107afc16  terminal snapshot
2bbefd96e65f2dff5b92fcabee8b8a22c206323e7d09cd24c1fdf9214b760e88  terminal requests
e980a4d14cb0ba452ed211f67fbcebe34860393f001d8b065531e596d3a52033  metadata chain
```

All 87 observations were checked in order. The terminal proof reached
the collector at 18:49:59 UTC and covered 2,184 recorded requests in
the series. The closure checker is offline. It cannot certify current
process ownership or liveness. The next physical run needs a new build,
on-device instruction checks, a new identity and a fresh host preflight.
