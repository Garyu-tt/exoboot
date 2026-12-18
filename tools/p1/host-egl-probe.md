# Native host EGL probe for P1

This probe qualifies one native host prerequisite for a future virtual GPU. It uses an EGLDevice-backed offscreen GLES2 pbuffer and does not create a window, select a VT, perform a modeset, or test a guest GPU. A successful result is not P1 completion or proof of display presentation.

## Build

Run the builder in a Linux environment with Python 3, `dpkg-deb`, an AArch64 GNU C compiler and its matching dynamic runtime. It downloads eight pinned, SHA-256-verified packages and extracts selected data files into a new directory. It does not install packages, run maintainer scripts, invoke `ldconfig`, or load a kernel module.

```sh
python3 tools/p1/build_host_egl_probe.py \
  --work-dir /path/to/new-egl-build \
  --package-cache /path/to/package-cache \
  --cc aarch64-linux-gnu-gcc \
  --sysroot-libs /usr/aarch64-linux-gnu/lib
```

`--work-dir` must be empty or absent. Reuse the package cache, but give each new build its own output directory so previous receipts survive. `--prepare-only` extracts driver libraries and headers on a machine without a cross compiler. The source defaults to the adjacent `host-egl-probe.c`; `--source` can select an explicit file.

The runtime combines NVIDIA 32.3.1 core/3D libraries from the same historical repository as the matching Switch BSP, Ubuntu Jammy libglvnd 1.4.0-1 dispatch libraries, and the compiler's ARM64 loader/libc runtime. Package SHA-256 values and source URLs are pinned in the builder. The builder checks AArch64 ELF identity and resolves every selected library's `DT_NEEDED` entry against the private library directory. It also includes NVIDIA's separately loaded EGL core and shader compiler, which are not completely described by `DT_NEEDED` alone.

The GPU firmware is a separate artifact: it is not replaced or installed by the EGL builder. Do not mix the 32.3.1 private driver set with global 32.7.2 libraries during qualification.

Outputs:

- `runtime/bin/host-egl-probe`, compiled with `-std=c11 -O2 -Wall -Wextra -Werror`.
- `runtime/lib/`, with the complete selected dynamic runtime and driver files.
- `runtime/nvidia.json`, selecting `libEGL_nvidia.so.0` through GLVND.
- `runtime/run-host-egl-probe.sh`, invoking the private loader with `--inhibit-cache --library-path` and setting `__EGL_VENDOR_LIBRARY_FILENAMES` for this process.
- `runtime/MANIFEST.json`, recording packages, compiler, source digest, every output digest and dependencies.
- `host-egl-probe-arm64.tar.gz` and `bundle-receipt.json`.

The private ICD selection follows [libglvnd's documented enumeration mechanism](https://github.com/NVIDIA/libglvnd/blob/master/src/EGL/icd_enumeration.md). The EGLDevice approach follows [NVIDIA's EGLDevice guidance](https://docs.nvidia.com/jetson/l4t/Tegra%20Linux%20Driver%20Package%20Development%20Guide/graphics_egldevice.html). No X11 or Wayland client library is needed by this probe.

## Prepared S27 GPU driver archive

The separately prepared GPU-only data archive contains exactly one module, the selected GPU firmware and an embedded manifest:

```text
modules/nvgpu.ko
lib/firmware/gm20b/*
lib/firmware/tegra21x/*
MANIFEST.json
```

The twenty-two firmware files contain eleven pairs of identical bytes: the source package's `gm20b` symlinks were flattened to their `tegra21x` targets. There are no symlinks, install scripts, network modules or bootstack files in this archive.

VM path:

```text
/srv/mirbi/memory/projects/exoboot-skrillex-p1-20261218/platform-source-audit/gpu-driver-candidates-s27.tar.gz
```

Size **762,425 bytes**, SHA-256:

```text
54d7c3f6eb662297d0f0e7abe51414c413155490374b06f1fc1eb7fe1baa1516
```

Its source identity and `nvgpu.ko` digest are recorded in [the platform source receipt](../../docs/evidence/p1-userspace-20261218/platform/platform-source-receipt.json). The module was recovered from a BSP whose kernel and DTB are byte-identical to S27. See [the platform audit](../../docs/p1-platform-audit.md).

## Physical qualification sequence

The designated physical-device operator owns the following steps and the serial session. Keep S27, its bootstack and the SD layout intact.

1. Finish and archive any active guest experiment. Record the host boot ID, `uname`, current `firmware_class.path`, GPU driver binding, nodes and dmesg before changing the RAM host.
2. Transfer and hash-check the GPU-only archive through the existing authorized transport. Extract it under a new RAM directory. Verify `nvgpu.ko` against the embedded manifest. Point the kernel firmware search path at that directory's `lib/firmware` while preserving the previous value in the evidence.
3. Load only the matching `nvgpu.ko`. Capture the return code, newly bound driver, GPU device nodes and new dmesg. Do not infer success from the existence of the `57000000.gpu` platform device alone. No `tegra-udrm` module or display change is part of this first test.
4. Transfer and hash-check the EGL runtime archive, extract it under another new RAM directory, and run the launcher from that directory. Capture stdout and stderr independently, plus the process exit code.

When setting the firmware directory in step 2, write the path **without a trailing newline**. Set `p1_firmware_dir` to the verified extracted archive's absolute `lib/firmware` directory, then use:

```sh
printf '%s' "$p1_firmware_dir" > /sys/module/firmware_class/parameters/path
od -An -tx1 /sys/module/firmware_class/parameters/path
```

Do not use `printf '%s\n'` or plain `echo`: this string parameter preserves a newline as part of the search directory. The kernel's sysfs read adds its own newline, so a correctly written nonempty path reads back with one final `0a`; an accidentally stored newline produces two. Preserve the byte-level before/after output. The [Linux firmware search-path documentation](https://cdn.kernel.org/doc/html/latest/driver-api/firmware/fw_search_path.html) explicitly warns that newline characters affect the path. On the first S27 native EGL attempt, the stored newline made the present `gm20b/NETB_img.bin` and fallback `tegra21x/NETB_img.bin` fail lookup with `-2`; changing only the parameter to its newline-free value was the required correction. Do not replace or rename firmware to work around that path error.

Run the EGL probe after the firmware path and module checks:

```sh
./run-host-egl-probe.sh --device 0 --frames 4 --timeout 30
```

The launcher is a shell script. If the RAM filesystem does not permit direct execution of scripts, invoke it with the existing host shell. Its private AArch64 loader must remain executable. The default expected GL vendor is `NVIDIA`; `--expect-vendor TEXT` supports deliberate qualification of another hardware backend, while the software-renderer rejection remains active.

The program enumerates devices, records client/display extensions, EGL vendor/version and the actual chosen config, creates a 64×64 RGBA8 pbuffer and a GLES2 context, and records the GL vendor, renderer, version and shader-language version. It then:

- Rejects `EGL_MESA_device_software`, llvmpipe, softpipe, lavapipe, swrast, SwiftShader and named software renderers.
- Rejects a GL vendor that does not match the requested vendor.
- Compiles and links a vertex/fragment shader pair and uploads triangle vertices through a GLES2 buffer object.
- Verifies all 4,096 pixels after each blue clear.
- Alternates red and green shader draws, waits for completion and reads back the full image.
- Checks known interior/exterior patches, triangle coverage, every pixel's color class, observed sample pixels and a full-frame FNV-1a checksum.
- Reports each frame's elapsed time and a final JSON result; shader, EGL, GL, pixel, cleanup or timeout errors fail the run.

A normal successful run exits 0 and ends with `"pass":true`, `"scope":"native_host_offscreen_GLES2"`, `"guest_gpu_tested":false`, `"presentation_tested":false`. Failure exits 1; invalid arguments exit 2; the internal timeout exits 124. Frame timing includes synchronization/readback and is diagnostic latency, not desktop FPS.

Preserve the complete JSONL, stderr, module/firmware evidence and relevant GPU counters from the same boot. A successful native draw establishes a host capability candidate. Guest VirGL, synchronization across the virtual device, scanout, input and KDE remain separate tests.

## Prepared build and validation evidence

The first successful ARM64 build was produced in the laptop's existing WSL cross-toolchain environment without installing software. The build directory is:

```text
C:\Users\mIrbI\Documents\Exoboot-Skrillex-Continuation\cab492c50379\p0\p1-host-egl-probe-20261218-v1\build-v2
```

`host-egl-probe-arm64.tar.gz` is **16,535,355 bytes**, SHA-256:

```text
c2558d64aa0d45ba04d7d2e447ccac5e34f1527841eeca747136c8280b33fa8b
```

Evidence under [platform/egl-probe](../../docs/evidence/p1-userspace-20261218/platform/egl-probe/):

- [runtime-manifest.json](../../docs/evidence/p1-userspace-20261218/platform/egl-probe/runtime-manifest.json): pinned packages, compiler, source, library digests and complete `DT_NEEDED` closure.
- [bundle-receipt.json](../../docs/evidence/p1-userspace-20261218/platform/egl-probe/bundle-receipt.json): prepared archive identity.
- [qemu-validation.json](../../docs/evidence/p1-userspace-20261218/platform/egl-probe/qemu-validation.json): ARM64 `--help` exits 0; a normal invocation without Tegra hardware exits 1 with `NvRmGpuLibOpen failed` and `pass:false`. This checks loading/failure behavior, not hardware rendering.
- [libc-abi-note.txt](../../docs/evidence/p1-userspace-20261218/platform/egl-probe/libc-abi-note.txt): the bundled libc declares a Linux 3.7.0 ABI baseline. Runtime compatibility with the actual 4.9 host must still be physically tested.
- [native-software-rejection.jsonl](../../docs/evidence/p1-userspace-20261218/platform/egl-probe/native-software-rejection.jsonl) and its [receipt](../../docs/evidence/p1-userspace-20261218/platform/egl-probe/native-software-rejection-receipt.json): the same source compiled on the cloud host reaches a real llvmpipe EGLDevice and rejects it with exit 1 even when `--expect-vendor Mesa` is supplied.

These are preparation and negative-validation results. The prepared build manifest deliberately records `physical_test_performed:false`; subsequent real-device evidence should be added separately.
