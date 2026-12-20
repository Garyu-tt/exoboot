<!-- SPDX-License-Identifier: MIT -->
# Optional EGLStream output-layer query experiment

This isolated compile test adds a potential **owner-side** measurement.
It neither connects to an existing process nor supplies an executable for
a device. It contains no vendor implementation, graphics binary, hardware
record, physical G09 identity or display recommendation. No SDK is needed.
The original EGLDevice source must be available separately. Its licensing
remains independent of this experiment.

## Why this could add information

Source positions refer to the unchanged local NVIDIA sample verified by
check.sh. No platform implementation is reproduced here.

* nvgldemo_win_egldevice.c lines 258–269 size the initial layer tables.
  Lines 602–626 select the DRM device and enable the original owner's client
  capabilities. Lines 694–725 map CRTC and plane selectors separately.
* Lines 978–1044 select a plane and provide setup rectangles. For a primary
  plane the default consumer layer comes from the **CRTC** mapping. For
  another plane the mapping uses the **plane**. The requested plane setup
  alone does not establish which physical buffer is currently scanned out.
* Lines 300–355 choose the actual layer index, create a local stream and
  attach the consumer. The enabled window retains that stream. Its separate
  surface slot is not the producer identity. nvgldemo_main.c lines 643–662
  create the producer surface on the global stream and lines 725–732 check
  the resulting dimensions.
* The vendor globals are local to the original translation unit. The
  candidate wrapper includes the unmodified source from its authorized
  include path, then adds a reader. A future optional build would compile
  this wrapper **in place of** the single original platform unit. Compiling
  a second copy creates different private state and cannot observe the
  active owner. The current running program has no such hook.

## Contract and limitations

layer_query.h contains the API. Only the current owner could call it
during a serialized interval following a confirmed swap, with the exact
display, stream, surface and a previously resolved eglQueryStreamKHR
function. It requires the single local consumer, stable topology, valid
original sample storage and an unchanged open file throughout the call.
It rejects fallback layers, wrong owners, contradictory IDs, invalid
indices, disconnected or transitioning streams, and changes between two
immediate observations. It outputs no handles or file descriptors.

The probe uses only existing EGL query functions and the existing DRM
descriptor and function table. It contains no open, client capability
change, modeset, commit, signal, GPU submission, readback or connector
reprobe. It reads no framebuffer handles. It does not drain EGL errors.
As with other EGL queries, a vendor query failure can affect thread-local
EGL error state. Query latency can also perturb timing. Do not mix this
diagnostic with performance measurements or run it during a pending
error check. This experiment provides no in-place retrofit.

A return of zero clears the result on absent or inconsistent mandatory
state. A return of one means two internally consistent reads, including
possible unknown fields. Neither result establishes an atomic snapshot.

| Field | Interpretation |
| --- | --- |
| stream_state | EGLStream state from the supplied query. Zero means unavailable. An empty stream cannot prove that a frame was displayed. |
| scope | P1_UNKNOWN unless the stream is connected, the DRM output extension is advertised, a unique filtered layer matches the enabled consumer handle and the queried attribute agrees. |
| P1_CRTC_LAYER | A verified selector for this CRTC only. Keep the candidate plane independent even if its KMS routing agrees. |
| P1_PLANE_LAYER | A verified selector for candidate_plane on the owner's existing device. It still needs its separate DRM attachment and rectangle evidence. |
| routed | P1_ROUTED requires both CRTC_ID links to the selected CRTC, ACTIVE=1 and a nonzero FB_ID. P1_INACTIVE marks an explicit zero link. Missing evidence yields P1_UNMEASURED. |
| present and value | Bit i denotes a readable known property at index i. A known zero differs from an unavailable value. Only a fixed numeric whitelist is retained. |
| transform | Standardized low bits for rotate-0, rotate-90, rotate-180, rotate-270, reflect-x, reflect-y using the advertised enum names and bit indices. Zero means no decoded transform. The original property remains in value when available. |

The EGL surface and CRTC mode dimensions are separate pairs, zero when
unavailable. SRC values are raw unsigned 16.16. CRTC_X/Y are retained as
reported, including possible sign extension. Interpret their low 32 bits
as signed pixel offsets. CRTC_W/H are integer pixels. Preserve absence
when converting to a downstream metadata format. A CRTC-only result
must never supply an EGL-bound plane ID to an offline geometry checker.

There is no current connector connection-status getter in this sample's
loaded function table that would avoid probing the connector. The
cached valid flag is only an initialization precondition. Do not use
it as a current connected=true. No DMA identity, framebuffer size or
pitch, layer composition, physical scanout or panel orientation is
established. Either the display driver or EGL may withhold properties.
A matched pair cannot exclude a change and reversion between the reads.

## Offline reproduction

Use the original Native17 build-01 as BUILD_ROOT and the earlier host
EGL build-v2/include as EGL_INCLUDE. Both variables must be absolute.
Run in this directory.

~~~sh
sha256sum -c SHA256SUMS
export BUILD_ROOT EGL_INCLUDE
sh check.sh
~~~

The script checks hashes for the relevant platform source, compatibility
header and graphics headers. It uses the original include ordering and
forced compatibility header. It compiles a Cortex-A57 AArch64 object
directly to the null sink and never links or executes it. GCC and Clang
separately compile and run only test_layer.c with in-memory display and
DRM stubs, no platform source, and no EGL or DRM library imports. Temporary
files remain local. Both test builds reported 3750 passing guards over
the two selection paths. The count includes ownership, argument and
allocation-release checks inside the stubs.

The synthetic cases cover a CRTC-only selector, a direct plane selector,
a missing or ambiguous query, differing selector and layer handles,
disconnection, a stale FB_ID, missing properties, inactive links, changed
geometry, a nonstandard rotation bit index, conflicting rotations,
sign-extended coordinates and duplicate properties. No hardware run is
implied.
