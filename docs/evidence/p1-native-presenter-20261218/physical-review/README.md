# Independent physical native presenter review

`independent-review.json` records an offline review by the CPU/input agent,
separate from the presenter/probe implementation and physical operator.

**PASS:** all 16 raw RGBA8 dumps match the independently constructed output
exactly: 14,745,600 pixels and 58,982,400 bytes, zero mismatches, zero rounding
tolerance. Each frame is 720×1280. GL 4.6 and GLES 3.2 outputs are pairwise
identical for all eight controlled states.

The review covers crop `(3,5,53,47)`, clockwise 90° rotation, aspect-preserving
letterboxing, both `Y_0_TOP` states, a GPU-painted partial update, negative
cursor position, retained hotspot on a move, premultiplied alpha, cursor hide,
resource unref/disable and reset to opaque black. The independent script uses
integer rational pixel-center coordinates and a small declarative source of
the probe's GPU-clear rectangles. It does not call the production geometry,
shader, probe oracle, GPU, emulator or device.

The physical archive is `native-presenter-physical-02.tgz`, 165,202 bytes,
SHA-256 `213cf25821d1bc02de933f999b84786bbcb798b04abcd25974f60dfac36f064f`.
Every extracted file is compared to its original tar member. Each raw frame's
SHA-256 and FNV-1a are independently recomputed. The reports and independent
expectations agree with the raw pixels, producer/consumer counters 1–8,
three created/three destroyed upstream context callbacks, four upstream
finish fences and successful native owner close per API.

The observed probe binary `436a1695…` and build manifest `a855317b…` match
the physical input-hash record. All 52 source files match the pinned source
archive, SHA-256, Git blob IDs and exact Exoboot `9729df83` / Skrillex
`f1d2d973` source objects. The pinned previously qualified EGL/VirGL manifests
are checked separately. This packet does not rehash every live shared library.
Raw renderer logs identify NVIDIA Tegra X1, GL 4.6 and GLES 3.2, driver 32.3.1.

The default presenter does not upload source pixels or read pixels back.
This qualification explicitly enabled composed-frame readback before swap.
GPU resource contents came from FBO/scissor clears; production EGLImage import
and real EGLStream producer/consumer queries were used. The original NvGlDemo
constant-blend-alpha notice remains visible in the raw stdout; all composed
output bytes nevertheless match the independent oracle exactly.

No guest driver, KDE, optical video, FPS, latency, utilization, or physical
rotation other than 90° is claimed. Separate anchor and output contexts follow
the reviewed cleanup source but have no numerical destruction counter in this
packet; the 3/3 counter refers specifically to upstream VirGL callbacks.

## Reproduction

Run `review-physical-pixels.py` with Python and NumPy. It reads all inputs and
writes only the new JSON output:

```sh
python3 review-physical-pixels.py \
  --packet /path/to/native-presenter-physical-01 \
  --archive /path/to/native-presenter-physical-02.tgz \
  --build-manifest /path/to/native-presenter-probe-build/manifest.json \
  --build-receipt /path/to/native-presenter-probe-build/receipt.json \
  --source-archive /path/to/native-presenter-probe-build/sources-v2.tar.gz \
  --egl-manifest /path/to/physical-gpu/egl/MANIFEST.json \
  --virgl-manifest /path/to/physical-virgl/virgl/MANIFEST.json \
  --exoboot /path/to/exoboot --skrillex /path/to/skrillex \
  --out /path/to/new-independent-review.json
```

The first audit invocation stopped before pixel comparison because it
initially classified expected CLI refusal exit code 2 by an incorrect command
name prefix. The script now checks the three exact frozen negative CLI case
names and their expected exit code. Source, physical archive and frames were
unchanged; the corrected invocation completed all checks.
