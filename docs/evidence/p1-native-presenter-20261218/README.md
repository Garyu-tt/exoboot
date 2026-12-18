# Optional native VirGL scanout sink

The host implementation is in `tools/p1/native-virgl-presenter.c`, with native
display ownership isolated in `native-output-device.c`. It implements the
portable Skrillex `SkrVirglPresenter` contract from `a9993cf5`. The unchanged
NVIDIA 32.3.1 MIT NvGL EGLDevice backend owns DRM/EGLOutput/EGLStream. The
unchanged upstream VirGL renderer borrows that initialized EGLDisplay; its
resources and contexts are destroyed before the native owner closes it.

The data path is GPU texture → EGLImage → GLES quad → EGLStream. The source
storage remains on the GPU. There is no CPU texture upload in the adapter.
Readback is off by default and can only be enabled through a separate explicit
qualification API; it must be disabled for performance measurements. Producer
and compositor fences and stream-counter waits have finite bounds. An outer
process watchdog is still required for native driver calls.

The caller explicitly chooses producer geometry and clockwise rotation, for
example `720x1280:90`. This advertises a 1280×720 virtual display only after the
native sink has opened. It does not modify the guest kernel or its display
driver. Source crop, resource Y orientation, display scaling and cursor
hotspot are handled independently. A premultiplied-alpha cursor is composed
on the GPU. Native absolute input backends can use the accompanying inverse
coordinate transform when their source coordinates require it.

Pixel storage follows upstream/QEMU scanout semantics; there is no speculative
BGRA channel swap. UNORM formats are copied directly. sRGB sources require the
existing texture-sRGB-decode extension to copy encoded framebuffer values.
Unsupported formats fail explicitly. One native owner is supported per process,
matching the unchanged NvGL sample's process lifetime.

## Confirmed controls

An independent reviewer ran actual Mesa software pbuffer draws through the
production composition functions. Asymmetric nonzero crops, both resource Y
orientations and all four rotations matched all 384 tested pixels. Cursor
controls covered negative positions, hotspots, premultiplied alpha, fractional
letterboxes and exact half-pixel boundaries. Bounded option parsing and failed
open cleanup were also exercised. The complete reports, frozen source
snapshots, test code and stdout/stderr are preserved here.

Three issues found during review were corrected: an OpenGL error query without
a current context on failed open; unsigned scanf overflow before validation;
and a lost cursor column caused by rounding a fractional scissor box. The
negative scissor result remains alongside the corrected result.

## Physical production-adapter control

The production adapter has now run on the physical Switch Lite with the
original NVIDIA 32.3.1 backend and unchanged upstream VirGL. The two separate
processes use desktop GL 4.6 and GLES 3.2. Each presents eight controlled
720×1280 frames with clockwise 90° rotation through native EGLImage import and
EGLStream. Both processes exit zero. Separate processes retain upstream's
existing API-format-cache lifetime; no driver or guest workaround is added.

An [independent integer-coordinate oracle](physical-review/README.md) verifies
all 16 archived RGBA dumps: **14,745,600 pixels and 58,982,400 bytes, zero
mismatches and zero tolerance**. The cases include asymmetric source crop,
both Y orientations, partial flush, negative premultiplied cursor position,
retained hotspot on move, hide, active-resource unref and reset. Real native
producer/consumer counters advance from 1 to 8 per API; each renderer creates
and destroys three upstream contexts and completes four finish fences.

[physical-control-01](physical-control-01/) preserves the immutable 165,202-byte
raw archive, per-file hashes, readable original logs, exact build manifest and
source archive. Its SHA-256 is
`213cf25821d1bc02de933f999b84786bbcb798b04abcd25974f60dfac36f064f`.
The pinned executable is `436a1695…`, built from Exoboot `9729df83` and
Skrillex `f1d2d973`. All 52 build-source files were independently checked
against their exact Git blobs. The physical boot ID and EGL/VirGL manifests
are retained with the input hashes.

Readback was explicitly enabled for this qualification before swap. Source
textures were painted by GPU clears; the production adapter performed no CPU
texture upload. These records establish native GPU composition and submission,
not optical panel observation, guest rendering, FPS or a latency benchmark.
Guest DRM/Mesa rendering, interactive input, KWin and Plasma remain separate
acceptance gates. The earlier software controls retain their narrower scope.
