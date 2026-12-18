# Native host VirGL probe

This probe qualifies the existing host graphics stack as an upstream VirGL renderer. It creates EGLDevice contexts through callbacks, then submits real VirGL commands using the **unchanged upstream test encoder**. It creates no guest device, window, DRM scanout, VT or display mode. Successful execution is a native-host prerequisite; it does not prove guest GPU acceleration or KDE Plasma.

The probe and builder do not modify an original distribution kernel, libc, Mesa, systemd, KWin or any other guest package. Those must remain unchanged in the final P1 runtime. The virtual device and host backend must satisfy their standard interfaces.

## Upstream and build inputs

The renderer is upstream **virglrenderer 1.3.0**, commit:

```text
ca50e008863837e094747a69974dde3ae148aeaa
```

The builder pins its [upstream source archive](https://gitlab.freedesktop.org/api/v4/projects/virgl%2Fvirglrenderer/repository/archive.tar.gz?sha=ca50e008863837e094747a69974dde3ae148aeaa) to SHA-256 `a52334a12e2994c88f4a693e0ab6c334ffc054e11da308be2c5bd3a2c30eb21f`. It compiles the original renderer and its `tests/testvirgl_encode.c` without source changes. The upstream [callback interface](https://gitlab.freedesktop.org/virgl/virglrenderer/-/blob/ca50e008863837e094747a69974dde3ae148aeaa/src/virglrenderer.h) permits a caller-owned GL context implementation.

Build options disable the renderer's own EGL/GLX winsys, GBM-dependent initialization, Venus, native DRM renderers and video. The probe's EGLDevice provider supplies the contexts. A `/dev/dri` node is not required by this path. GL errors remain enabled as failures.

Additional pinned Ubuntu ARM64 packages provide libepoxy 1.5.10 and libOpenGL 1.4.0. Their data files are extracted into the private build directory; nothing is installed. `libOpenGL.so.0` permits desktop-GL dispatch without adding an X server or X11/GLX package tree. The add-on reuses the already qualified NVIDIA 32.3.1 EGL runtime, including its private loader and libc.

```sh
python3 tools/p1/build_host_virgl_probe.py \
  --work-dir /path/to/new-virgl-build \
  --egl-build /path/to/qualified-egl-build-v2 \
  --package-cache /path/to/package-cache \
  --cc aarch64-linux-gnu-gcc \
  --ar aarch64-linux-gnu-ar \
  --jobs 4
```

Requirements are Python 3 with PyYAML and tarfile data-filter support, Meson, Ninja, `pkg-config`, `dpkg-deb` and the existing AArch64 GNU toolchain. The `--egl-build` directory must contain the previously built `runtime/` and `include/`. The builder verifies the exact base manifest and every listed base file before compiling. Its output directory must be new or empty; failed and previous attempts remain separate.

The build produces:

- `runtime/bin/host-virgl-probe`.
- `runtime/lib/libvirglrenderer.so.1`, `libepoxy.so.0`, and `libOpenGL.so.0`.
- `runtime/run-host-virgl-probe.sh`.
- `runtime/src/`, including the probe and unchanged upstream encoder files.
- `runtime/licenses/` and `runtime/MANIFEST.json`.
- `host-virgl-probe-arm64-addon.tar.gz`, build logs and `bundle-receipt.json`.

Every selected ELF is checked as AArch64, and its `DT_NEEDED` entries must resolve against the add-on plus the existing private EGL runtime. The manifest records source identity, packages, compiler, command, file digests and required base files.

## Prepared ARM64 artifact

The prepared build is under the laptop's existing WSL task directory:

```text
C:\Users\mIrbI\Documents\Exoboot-Skrillex-Continuation\cab492c50379\p0\p1-host-virgl-probe-20261218-v1\build-v1
```

| Artifact | Size / SHA-256 |
| --- | --- |
| `host-virgl-probe-arm64-addon.tar.gz` | 679,012 bytes; `e355bb470cd702502bb117bd907ab3a863da8310684180feda7bbe1c09d7013f` |
| Probe ELF | `8616ba09cadd70ef6eea63ab9991dfeaa571342979a03c3dde5c114fd18fd19f` |
| Probe source | `7a791c75cba06085c728a99e67701edd943f19556da279a5154cfa6d8fd890c3` |
| Add-on manifest | `b3a19ac28524ccdde20dd3fbfa3cc38fdc159139179967923ae0306074ba1f87` |
| Required EGL base manifest | `291a18b933acdbf02c42d598e1116c8f2f7517a5ea991c2b887efe6048850c9d` |

The matching base EGL bundle remains `c2558d64aa0d45ba04d7d2e447ccac5e34f1527841eeca747136c8280b33fa8b`. See [the EGL build recipe](host-egl-probe.md). This add-on does not replace base libraries, firmware or kernel modules.

## Physical qualification

Only the designated physical-device operator performs these steps through the existing authorized interface. Finish and archive active work first. Preserve S27, the host boot and the accepted SD configuration.

Transfer the add-on, verify its archive and manifest hashes, and extract it under a new RAM directory. Verify the existing base runtime against its manifest. Keep the already corrected GPU firmware path unchanged: the search-path parameter must not contain a stored newline. The add-on does not load modules or alter that parameter.

From the add-on directory, pass the **absolute path of the existing qualified EGL runtime** as the launcher's first argument:

```sh
sh ./run-host-virgl-probe.sh /absolute/path/to/qualified-egl-runtime \
  --api gles --device 0 --frames 4 --timeout 60 \
  --output /run/new-virgl-gles-attempt-directory
```

`--output` must name a new absolute directory. The probe creates it exclusively and refuses to overwrite an existing run. Preserve stdout JSONL, stderr, exit status, start/end uptime, host boot ID, executable/library hashes and relevant dmesg in the operator's separate capture. The launcher selects the existing private NVIDIA ICD and invokes its loader with the add-on and base library paths; it does not install a global ICD or run `ldconfig`.

After the GLES result has been archived, a separate `--api gl` run can qualify desktop OpenGL with its own output directory. Neither API's success implies the other's success. Do not pass `--allow-software-for-testing` for a physical hardware qualification.

## What is actually checked

The probe records host identity, EGL device/display extensions, vendor, renderer, GL/GLSL versions and all requested context versions. Unsupported version attempts are logged before the renderer chooses a supported version. The default expected vendor is `NVIDIA`; named software renderers and `EGL_MESA_device_software` are rejected.

The real VirGL sequence then:

1. Queries and saves capsets 1 and 2, including their binary bytes and reported limits.
2. Creates an RGBA8 render target and vertex buffer, attaches resource backing, creates a surface and binds the framebuffer.
3. Creates/binds TGSI vertex and fragment shaders and the required rasterizer, blend, vertex and viewport states through the upstream encoder.
4. Clears the target to blue, submits the encoded command stream, waits for a renderer fence and reads all 4,096 pixels back through `virgl_renderer_transfer_read_iov`.
5. Uploads a triangle, alternates red and green vertex colors over four frames, submits draw commands, waits for fences and reads back the complete image again.
6. Requires 1,152 foreground and 2,944 background pixels for every draw, checks known interior/exterior patches and rejects unknown pixel colors. It also checks context cleanup.

The output directory retains `caps-*.bin`, `commands-*.bin`, `clear-*.rgba` and `draw-*.rgba`. Pixels are 64×64 RGBA8 in the renderer's readback order. Their hashes come from the returned bytes. The expected FNV-1a 64-bit hashes are:

| Image | FNV-1a 64-bit |
| --- | --- |
| All-blue clear | `d2bfb75560f4c325` |
| Red triangle on blue | `a5974c516a3c7525` |
| Green triangle on blue | `fd935965e7a08e25` |

For four frames there must be eight successful submissions and eight retired fences. Per-frame elapsed times include synchronization and readback and are diagnostic latency, not desktop FPS.

A hardware candidate succeeds only with exit 0 and a final record containing `pass:true`, `scope:"native_host_virgl"`, `hardware_candidate:true`, `software_test:false`, `guest_gpu_tested:false`, and `presentation_tested:false`. Errors exit 1, invalid arguments exit 2, and the internal timeout exits 124. Vendor and renderer strings are preserved alongside actual command execution and pixel checks; a version string alone cannot pass.

## Existing validation and its limits

[Build and control evidence](../../docs/evidence/p1-userspace-20261218/platform/virgl-probe/) includes:

- [ARM64 runtime manifest](../../docs/evidence/p1-userspace-20261218/platform/virgl-probe/runtime-manifest.json) and [bundle receipt](../../docs/evidence/p1-userspace-20261218/platform/virgl-probe/bundle-receipt.json).
- [Software control receipt](../../docs/evidence/p1-userspace-20261218/platform/virgl-probe/software-controls.json) and [complete control archive](../../docs/evidence/p1-userspace-20261218/platform/virgl-probe/software-controls.tar.gz), with both API logs, capsets, command bytes and pixel readbacks.
- [ARM64 QEMU startup/failure control](../../docs/evidence/p1-userspace-20261218/platform/virgl-probe/qemu-validation.json).

The final native source passed GLES 3.2 and desktop GL 4.5 software tests on llvmpipe with four frames per API, eight submissions/fences, all expected pixel counts and balanced context destruction. Both runs explicitly report software testing and no hardware candidate. The same final native binary's normal mode rejects the software device with exit 1. These controls check the protocol producer and the assertions.

The ARM64 binary's `--help` exits 0 under QEMU. An ordinary invocation without Tegra hardware exits 1 with missing EGL device capability and `NvRmGpuLibOpen failed`; it does not report a rendering pass. This checks loader/dependency and failure behavior only.

The prepared manifest deliberately says `physical_test_performed:false`. Real-device results must be added separately. Even a successful native VirGL test leaves the standard guest virtual-GPU transport, guest driver binding, synchronization, display scanout, input and stock KDE session to be implemented and physically accepted.

## Subsequent physical qualification

The exact prepared ARM64 add-on subsequently passed both native API paths on
the physical Switch Lite: GLES 3.2 NVIDIA 32.3.1 and desktop GL 4.6.0 NVIDIA
32.3.1. Each run completed eight VirGL submissions and fences, four shader-drawn
frames with all expected pixels, balanced context cleanup and exit 0. The
[physical packet](../../docs/evidence/p1-userspace-20261218/platform/virgl-physical/README.md)
retains raw command buffers, capsets, RGBA readbacks, driver identity and dmesg.
Its scope remains native host rendering, with guest GPU and presentation false.
The build-time manifest was preserved unchanged.
