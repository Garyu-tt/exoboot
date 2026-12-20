# Switch Lite landscape output

The physical observation places the top of the desktop on the viewer's
right. Rotate the virtual output a quarter turn counterclockwise from
the previous 90° clockwise presentation. The resulting **absolute**
presenter angle is 0°. Keep the Ubuntu mode at 1280×720.

| Profile | EGLStream producer requested | Presenter angle | Guest display offered |
| --- | --- | ---: | --- |
| [G09](../p1-g09-native17-physical-20261220/G09-READY-2231.md) | 720×1280 | 90° | 1280×720 |
| [Selected host output](display.json) | 1280×720 | 0° | 1280×720 |
| Rejected portrait alternative | 720×1280 | 0° | 720×1280 |

The new producer size is important. Keeping the old portrait dimensions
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
