# R34 - locally approved USB screenshot

First screen-observation service on EMX1. The existing Nyx screenshot
framebuffer and host XRGB8888 decoder are reused. The local Remote page
arms the next Capture button or three-finger screenshot gesture for
60 seconds, bound to an active USB generation. The gesture captures
one immutable 1280x720 XRGB8888 snapshot into RAM; no SD write is needed.
The host receives sequential 500-byte chunks with offset, total length,
CRC and generation checks. The snapshot expires after 5 minutes and is
released on completion or session teardown. No arbitrary memory read,
remote input, or unattended screen recording is enabled.

The host starts tools/exoboot/meapi_screen.py with the exact test VID/PID
and a new .ppm output path, then the operator arms and captures one
screen. Reconnect before opening a new session if the preceding client
left its generation active. Physical throughput and frame orientation
remain unverified. This is a first diagnostic screenshot, not live KVM.

C acceptance: full synthetic 3686400-byte image, 7373 chunks, malformed
offset, absent consent, consumed image and different generation.
Python: 3 tests including full image reconstruction. ARM firmware build
passes; active R29 on physical Switch unchanged. No SD present on host.
R29 prior physical PING/STATUS and user-confirmed local UI response
recorded; R34 requires a new physical test.
