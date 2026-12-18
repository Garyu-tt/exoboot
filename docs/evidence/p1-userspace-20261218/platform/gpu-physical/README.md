# Physical native Tegra X1 EGL qualification

Date: 2026-12-18. Result: **PASS for native ARM64 host offscreen GPU rendering**.
This is a host-backend qualification, not guest graphics, display presentation,
desktop FPS or KDE acceptance.

The exact S27 BSP `nvgpu.ko` was loaded into the existing RAM host. Its source
package contains a kernel and DTB byte-identical to the accepted S27 host.
The NVIDIA 32.3.1 userspace was extracted into a private runtime directory;
no BSP package installation, boot change or SD write was performed.

## Identity

| Item | Value |
| --- | --- |
| Host boot ID | `6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6` |
| Host architecture / kernel | AArch64 / `4.9.140-l4t` |
| Driver module SHA-256 | `8ec7311330cfa843205d9184b15d2c1c3a3c09adb9c1105273300a54ffc20356` |
| Probe source SHA-256 | `0b59318cc25e1fe4ae95390864ef1a1b96c821e0cc13a8824c18b5fa34204680` |
| Probe executable SHA-256 | `9252bebee20b729aebf79aab47350867ddd79920fb6a728ce5ec7c23543f3d8d` |
| Private runtime archive | 16,535,355 bytes; `c2558d64aa0d45ba04d7d2e447ccac5e34f1527841eeca747136c8280b33fa8b` |
| Evidence archive | 115,642 bytes; `84d98ae4a9946d48c96feb4024554fddf10088cea68316a472295a2000139f0c` |

[gpu-physical-01.tgz](gpu-physical-01.tgz) contains 39 regular files: before/after
module and firmware-path state, dmesg, both probe attempts, the executable
manifest, exact source and launcher. [archive-index.json](archive-index.json)
records members and digests. Selected files are also present directly in this
directory. The [independent review](independent-review.json) verified archive
identity, extracted members, selected copies and probe semantics.

## Failure retained and corrected

`egl-test-01` timed out with exit 124. The initial module-load script wrote
the firmware search directory with a trailing newline. The kernel retained
that newline in the parameter; the present `NETB_img.bin` could not be found.
The before/after byte captures are in `gpu-path-fix-01/`.

Writing the same path with `printf '%s'` removed only that extra newline.
The module, firmware and probe binary were unchanged. `egl-test-02` then
exited 0 on the same host boot. The failed attempt is preserved, not replaced
by the later successful record. The reproducible builder and procedure are
in [host-egl-probe.md](../../../../../tools/p1/host-egl-probe.md).

## Actual successful result

[egl-test-02/stdout.jsonl](egl-test-02/stdout.jsonl) records:

- EGL 1.5, vendor NVIDIA.
- GL vendor `NVIDIA Corporation`.
- Renderer `NVIDIA Tegra X1 (rev B) (nvgpu)/integrated`.
- Version `OpenGL ES 3.2 NVIDIA 32.3.1`.
- Four 64×64 RGBA8 frames with real compiled vertex/fragment shaders.
- Each frame: 4,096 verified clear pixels; after the draw, 1,152 triangle
  pixels, 2,944 background pixels, zero unknown pixels and zero checked-patch
  mismatches. Triangle color alternates red/green.
- Final `pass:true`, `guest_gpu_tested:false`, `presentation_tested:false`.

The probe validates shader compilation/linking, real draws, GPU completion,
pixel readback and loaded NVIDIA library paths. It rejects software renderers;
the separate llvmpipe control exited with failure as intended. Per-frame
elapsed times include synchronization and readback and must not be converted
into a KDE or display FPS claim.

## Next acceptance boundary

Upstream VirGL command execution through this native driver, then standard
virtio-gpu integration with unchanged guest Mesa, remain separate gates.
Guest scanout, input, sustained KWin/Plasma behavior, actual frame rate,
CPU/GPU load, memory use and video on the real panel are not established by
this packet.
