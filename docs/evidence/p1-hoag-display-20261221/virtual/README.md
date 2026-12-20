# Hoag virtual landscape projection

This opt-in presenter changes the **virtual** orientation from 90° to
0° clockwise, equivalent to a further 270° clockwise. It preserves the
guest's 1280×720 mode, the existing NVIDIA 720×1280 window request, the
GL viewport and the physical mode. The [measured CRTC](../g09-mode.json)
rules out a direct 1280×720 window in the current 1:1 plane setup.

This is a locally built candidate. G09 retains its own original presenter,
90° argument, capture schema and verifier. Neither that running process
nor any Ubuntu component is modified by this test.

## Separate host implementation

[The patch](hoag-virtual.patch) applies to a private copy of
[the original presenter](../../../../tools/p1/native-virgl-presenter.c)
with SHA-256 `97fc14cbf53c85d4408ff8f53bb396b62a2c1e7aa9422c1ef2083c6794a51bef`.
It uses [hoag-virtual.h](hoag-virtual.h) and the original geometry module.
The resulting source SHA-256 is
`cd93b3c72289e71384d57f573ba1a045dd3d71a5d80859851edd53d88ebd33fc`.
Keep the source paired with the header. The original source remains
available for reproducing historical observations.

| Output argument in this build | Top-first normalized guest to producer | Hypothesis about the downstream handheld mapping |
| --- | --- | --- |
| `720x1280:0:wide` | (u, v) | Same normalized axes |
| `720x1280:0:wide-y` | (u, 1−v) | Vertical reflection |

The first option implements the requested turn. The second is a separate
control for a possible reflection. No automatic mirror detection is used.
The importer handles the texture origin independently for either option.
Both draw paths use the same normalized positions for the guest texture,
cursor and hotspot. The patch also changes the advertised display,
clip rectangle, texture filter, open record and capture metadata. There
is no additional framebuffer, CPU upload or generated substitute image.

For a full scanout, the GL viewport maps virtual positions into a
720×1280 producer with factors 9/16 and 16/9. Under the matching downstream
mapping a logical 64×64 square occupies 36×113.78 producer pixels and
returns to square proportions on the handheld. If the panel instead
applies a different transform, this compensation will be wrong. Separately
measured glyph axes are necessary. A centered cursor cannot decide parity.

A 720-column producer has only 720 independent horizontal samples.
Nearest filtering omits 560 source columns. Under ideal linear filtering
every column contributes, with a possible cost in sharpness. Whole textures
use linear filtering and clamp-to-edge. Cropped textures retain nearest
sampling to avoid blending in another part of a resource. Each scissor
edge is rounded independently, including exact pixel-center ties. The
continuous inverse supports geometry checks. Evdev routing is unchanged.

## Local checks

Use a sibling Skrillex checkout or set `SKRILLEX_ROOT`. Run from this
folder with GCC, Clang, GNU patch, the ARM64 cross compiler and QEMU user
mode available.

```sh
sha256sum -c SHA256SUMS
python3 -IB check_view.py
python3 -IB review_cli.py
```

[Geometry results](geometry.txt) cover GCC, Clang, GCC with UBSan and
AArch64 under QEMU Cortex-A57. For each of the two options, each run checks
3,686,400 mappings across both storage origins, full and offset sources,
163,840 cursor points, 921,600 inverse positions and 2,000 half-pixel
boundary decisions. The harness extracts the patched C drawing code and
uses the real geometry and device adapter with CPU stubs. The filter
footprint is mathematical. Hardware sampling and optical sharpness
remain unmeasured.

[Parser results](arguments.txt) use the original Skrillex CLI fragment
and command composition. The tests stop before reading any image. The
reference and both modified vectors differ only at index 24 and produce
the same 404-byte kernel command. Each compiler run also checks 14 invalid
inputs per vector. The host parser checks the exact mode string separately.

| NUL-separated S36 proposal | Bytes | SHA-256 |
| --- | ---: | --- |
| Original | 1040 | `fdbb834aa9efd8de741ffcfb0e60666f1116df6a17f2857148ea6fd03f0a8814` |
| Virtual landscape | 1044 | `95344f261eb5c32b875e54d88706c6f268d64132a94fcc4ad58956b252cfc0f1` |
| Reflection control | 1046 | `5693e18403d864f8a50b65c9b91aa8793bc124a651aac06b655dff6aa0eff76f` |

## ARM64 build comparison

The local reference was the [instrumented Native17 candidate](../../p1-stock-native17-candidate-20261220/README.md).
The recorded compile-native-virgl-presenter options were reused with the
patched source, an extra header path and a fresh destination. Repeating the
recorded integrated link with only another output path reproduced the
reference binary exactly. The candidate link changed only object argument
104 and the output path at 131. Two links produced identical bytes and
retained all eight dynamic dependencies in order.

| Local artifact | Bytes | SHA-256 |
| --- | ---: | --- |
| Reference executable | 668536 | `1c6348d5547b4b0415cd146e0f88a628af53f9f1fa90b9b27fbf9a10a2589618` |
| Changed ARM64 object | 33464 | `9048ab19e901767ff3034f10e310e683927c99811c66e1410a19d086a2fee319` |
| Virtual executable | 668504 | `01d3a99667a0439c73ac3722804d84e54f66e6c0a20267021480b598e405513a` |

The linked variant was also checked in an empty directory under QEMU
Cortex-A57. For each argument it rejected duplicate output, device 1,
conflicting profile, duplicate network setting, missing GPU and missing
installed1280 options at the CLI. Device 0 is an explicit spelling of
the default. Both default forms reached the missing kernel/initrd error.
No guest ran. These are local build observations only. A deployment needs
a fresh package, matching controls, an independent reader for the
`p1-hoag-virtual-capture-v1` schema and a paired observation of actual
guest content on the panel. No physical orientation or 3D result is
claimed here.
