# Switch Lite landscape output

**Update from the [physical G09 inspection](#crtc-at-open)**. Do not send
the direct landscape window to the measured portrait CRTC. The following
proposal and checks are retained to reproduce the original experiment.
They establish the desired virtual orientation only.

The physical observation places the top of the desktop on the viewer's
right. Rotate the virtual output a quarter turn counterclockwise from
the previous 90° clockwise presentation. The resulting **absolute**
presenter angle is 0°. Keep the Ubuntu mode at 1280×720.

| Profile | EGLStream producer requested | Presenter angle | Guest display offered |
| --- | --- | ---: | --- |
| [G09](../p1-g09-native17-physical-20261220/G09-READY-2231.md) | 720×1280 | 90° | 1280×720 |
| [Direct candidate, rejected on G09](display.json) | 1280×720 | 0° | 1280×720 |
| Rejected portrait alternative | 720×1280 | 0° | 720×1280 |

This tested the effect of changing the producer size. Keeping the old portrait dimensions
while setting 0° would also change the guest mode. A fixed-size landscape
image fitted in that portrait rectangle would cover only 720×405 pixels.

The [selector](hoag_output.py) accepts only the recorded 30-argument
S36 baseline. It replaces one host argument with
`--gpu-output=1280x720:0`. The kernel command line, guest files and input
devices are unchanged. The new NUL-delimited vector has 1,039 bytes.
Its hash and the previous hash are distinct. Historical verification
must keep the original G09 and S36 records. A future physical run needs
its own matching evidence and must record the actual opened mode.

The [presenter](../../../tools/p1/native-virgl-presenter.c#L477-L529)
chooses the rotation and output at open. The
[device adapter](../../../tools/p1/native-output-device.c#L10-L41)
requests a producer window in the current mode and checks its dimensions.
The request does not reprogram the panel or change an already open stream.
The driver's acceptance of a landscape producer and the downstream plane
transform remain physical checks. A square source cursor and correctly
oriented, readable asymmetric text on the handheld panel are required
before drawing conclusions about the original distortion.

From this directory, run `python3 -B test_output.py` to check the selected
argument, orientation, guest dimensions and rejection of changed baselines.
The offline BusyBox check of the regenerated proposal also passed all 82
controls, including its pre-existing refusal to start with unresolved
predecessor state. No run was started by these checks.

## Coordinate and output checks

Run `python3 -IB check.py` from this directory. The default assumes a
sibling Skrillex checkout. Set SKRILLEX_ROOT to override it. The test
uses pinned source fragments, the geometry implementation and the output
device adapter. The EGL and demonstration interfaces are stand-ins.

[Recorded runs](coordinate-results.txt) with GCC, Clang and AArch64 under
QEMU Cortex-A57 checked both Y conventions across 1,843,200 scanout
coordinates, 14 marker anchors and 81,920 cursor points per build.
The selected scale was 1 with zero offsets. A 64×64 cursor stayed square.
The adapter rejected a returned portrait size and a missing stream.
These tests do not measure hardware scanout or touch input.

## CRTC at open

The retained [READY snapshot](../p1-g09-native17-physical-20261220/G09-READY-2231.md)
yields a direct startup observation. The vendor message is on stdout in
serial.log at byte 85, before the stock guest starts. In the copy of
nvgldemo_win_egldevice.c used by Native17 (SHA-256
`d996f0c0b6ee4c5cdf89309e36d46ce685a2d9e0fa14d6d511f592514f3514b4`)
lines 947–953 read hdisplay, vdisplay and vrefresh from the chosen CRTC.
The 27-byte line including LF reads `Demo Mode: 720 x 1280 @ 60`.
At offset 1,673 in runner.log the presenter reports native 720×1280,
guest 1280×720 and rotation 90°. The imports for resource 5 and resource
4 report a 64×64 cursor and a 1280×720 Xorg texture.

Run `python3 -IB review_mode.py "$G09_READY_DIRECTORY"` to reproduce
[g09-mode.json](g09-mode.json) with the private snapshot. The checker
verifies the snapshot and both complete prefixes, including the precise
line positions. The public report omits the private serial contents.

With current mode and a zero origin, the vendor plane setup at lines
1014–1019 requests equal source and destination sizes. A 1280×720
destination extends 560 pixels past the right edge of a 720×1280 CRTC and
leaves 560 rows uncovered. The driver could reject or clip it. No such
attempt was made. This is a startup observation. Active plane properties,
downstream orientation and actual application pixels require separate
evidence. The requested relative correction is 270° clockwise on the
**virtual** image. A physical implementation must preserve the Ubuntu
1280×720 mode and stay inside the 720×1280 output.
