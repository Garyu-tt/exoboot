# G11 resource 5 and cursor opacity

Static, local source review. The supplied archive observation is a cursor
import of resource 5, producer texture 3, 64×64, format 2, flags 1. No log,
photo, renderer, driver or hardware was opened for this review.

## What that observation proves

* Skrillex `source/virtio_gpu.c:461–492` takes the format unchanged from
  either resource creation command. The 2D branch supplies flags 1, but a
  3D command can supply the same flags. The opcode remains unknown.
* `tools/virgl/virtio_gpu_virgl.c:180–187,47–58,103–120` forwards the
  format to VirGL, rejects any disagreement in returned resource format,
  checks the cursor size, and passes its texture descriptor to the sink.
  The import therefore identifies both guest resource and VirGL format.
  It does not identify the DRM cursor plane's pixel contract.
* Exoboot `docs/evidence/p1-g09-native17-physical-20261220/handheld/README.md:57–60`
  records 2 as B8G8R8X8_UNORM and 1 as B8G8R8A8_UNORM in the reviewed
  VirGL header. X8 gives no alpha guarantee.
* Exoboot `tools/p1/native-virgl-presenter.c:216–262` creates a separate
  GLES texture from the producer's EGLImage. The import record prints the
  source texture ID and resource format. Neither the internal GL channel
  layout nor the sampled fourth byte appears there.

The base presenter, virtual patch and header, GPU source and adapter matched
the five corresponding SHA-256 values in
`docs/evidence/p1-hoag-display-20261221/cursor/inputs.sha256`. Applying
the patch as text in memory produced the Native18 presenter source digest
`cd93b3c72289e71384d57f573ba1a045dd3d71a5d80859851edd53d88ebd33fc`.
In this derived file lines 206–207 mark X8 opaque, line 282 handles texture
Y origin independently, and lines 292, 328–331 and 488 force output alpha
to one even though the cursor draw passes zero as its own opaque argument.
Premultiplied blending then contributes zero background color throughout
the visible cursor quad. Dark RGB in the cursor padding would remain dark.
The code does not establish what RGB the guest actually supplied.

## Minimal discriminating measurements

1. Link the frame's cursor resource to its latest import and generation.
   The P6 contains composed RGB after the cursor draw. At full scanout,
   wide-y maps top-first edge coordinates to (9x/16, 16(720−y)/9).
   A stationary 64×64 footprint centered near (659,379) projects near
   (371,606), extent 36×113.78. A top-left feature becomes bottom-left.
   Compare the footprint and background continuity. Position and hotspot
   are absent from this metadata. P6 cannot reveal guest alpha.
2. To isolate an earlier loss, verify the creation opcode, cursor plane
   contract and transfer history first. For a qualified full 2D transfer,
   stage all 16,384 bytes at transfer time, commit only after successful
   completion and fence, then compare against a 64×64 unblended sample
   of the actual imported texture at texel centers before opacity forcing.
   Normalize row order and channels once. Invalidate the sample on reuse,
   mutation, possible GPU writes, failed completion or partial coverage.
   A later UPDATE can refresh the backing. See Skrillex
   `source/virtio_gpu.c:703–744,779–795`.
3. Keep only coverage and mismatch counts for all four channels. Matching
   nontrivial, independently qualified alpha through the sampler locates
   forced opacity at the presenter. A pre-shader mismatch needs separate
   producer-storage and consumer-sampling tests. Uniform or unqualified X
   bytes cannot establish recoverable alpha. Never infer it from black.

The existing synthetic two-boundary experiment in
`p1-hoag-display-20261221/cursor/README.md:33–74` tests the adapter and
shader behavior separately. Its software storage control leaves the real
VirGL and Tegra transfer path unmeasured.
