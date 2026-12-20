# G08 original client and Switch Lite display observations

On the same physical Native16 run, the [ready prefix](G08-READY-1752.md)
was followed by one clients command. The reader checked all 576 bytes of
the echoed command, six file checks, and the complete guest result. The
original Ubuntu xdpyinfo returned **0**, display 0, VT 2. The script checks
for one screen and positive dimensions before reporting success. It also
dispatched the xmessage supervisor. That record gives no proof of a mapped
window. Authentication material and raw logs stay private.

| 2026-12-20 UTC | Stage | Snapshot SHA-256 |
| --- | --- | --- |
| 17:52:26.869092 | READY, producer 1567 | `f7d15a0cbb0963a37dd5e5aef5baf8b7e567a7a368330b74dc31a9a5dc67aa4c` |
| 18:37:55.669799 | Authenticated client | `688280246f89eb47670d3fefdc47d23c04857fe3e5c02c0ffffbb9d01caa82dd` |
| 18:37:57.564868 | Separate boundary, producer 1567 | `6b1068c80bfeacba5422b377ddf46bff520978cd9249a96661ddade01b709a76` |
| 18:39:16.291869 | No later resource yet | `ae25b58957ba1d30bde855ff574d5f6673c6bb6975cc1f733f99833062edf54e` |

The three post-input serial prefixes above were 94,076 bytes each,
SHA-256 `3bba7c5cbdd75a106d92ae3340bc73ee8d3960b1d643ecf8d67bab248f7db6c8`.
The ordered interval verifier accepted the first three stages. Resource
4 and cursor 5 were still current at the last cut. A resource producer
strictly above the separate boundary is required before requesting capture.

## Read-only host observations

Two checks via the existing exclusive queue compared the running arguments,
boot ID and start tick before reading sysfs and memory counters. The device
clock and receipt clock are distinct. Digests below cover the entire marked
response through its final CRLF, excluding command echo and shell prompt.

| Device UTC | Queue | Bytes | SHA-256 |
| --- | --- | ---: | --- |
| 18:38:55 | 0143 | 491 | `4985de35c1a1be0260d275230d61a981ef44febb6019abe5087dab0046936606` |
| 18:41:32 | 0144 | 716 | `819b73d5ba8e1db938feb25bdcbdfdf63741d092c2e5d06652ecc025b3aa80bf` |

* Linux 4.9.140-l4t. Both the **host** card0 and renderD128 driver links
  resolved to tegra_udrm. The guest devices with the same node numbers
  belong to a different kernel. The host GL renderer reported Tegra X1
  nvgpu. VirGL borrowed the display with one scanout and two capsets.
* Host fb0 was tegra_fb on tegradc, U:720x1280p-60, 32 bits per pixel,
  stride 2,880 bytes, virtual 720 by 1280, rotate 0. fb1 had virtual
  0 by 0. fbcon reported rotate 3. No connector status or active plane
  rectangles were returned by the sysfs survey. The framebuffer-console
  setting does not establish the EGL output transform. Mode refresh gives
  no measurement of application FPS.
* MemTotal 4,087,612 KiB, MemFree 2,155,376 KiB and CmaFree 515,072 of
  524,288 KiB. General free by subtraction was 1,640,304 KiB during this
  run. Runner RSS and HWM were 365,168 KiB, with 338,076 anonymous,
  27,092 file-backed and zero shared-memory KiB. Guest, translation,
  graphics and remaining process mappings cannot be separated from that
  total. A new run needs a fresh post-closure assessment.

## Second physical view

The handheld photograph marked 20:38:56 local time shows a checker pattern
and a dark region with a small bright feature. No readable guest marker
is visible. Numeric analysis of the private, unrotated 1440 by 2560 image
fitted four edges in green using 17 by 5 windows along and across each
edge. At half contrast the camera TL, TR, BR and BL intersections were
(353.5,649.4), (1118.5,661.2), (1112.4,1967.9), (381.9,2003.7).
A homography to 720 by 1280 followed by (v,720-u) gives handheld bounds.

With a 5 by 5 green mean in the central area, threshold 110, the region
spans 113.67 by 35.41 equivalent panel pixels centered near (608,351).
Varying threshold 90 to 140 in tens and edge fractions .35, .50 and .65
gave aspect 3.00–3.28. This includes the [cursor model](cursor/README.md)
prediction of 113.78 by 36 for a 64 by 64 square with exchanged normalized
axes. Neither the resource identity of that region nor its alpha, reflection,
rotation direction or exact capture time is established. Use a paired
asymmetric glyph measurement before changing the output transform.
