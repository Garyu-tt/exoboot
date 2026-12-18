# Native VirGL GPU image presented through NVIDIA EGLStream

Both GLES 3.2 and OpenGL 4.6 native paths passed on the physical Switch Lite.
The unchanged upstream VirGL renderer created a texture and rendered the
qualified clear/triangle sequence on NVIDIA Tegra X1. The optional host adapter
imported that existing texture through EGLImage into a separate native GLES
context and submitted it to the existing NVIDIA EGLOutput/EGLStream consumer.
No CPU pixel upload supplies the presented image. CPU readback is used only
for independent validation of the GPU-produced result.

For each API, four swaps succeeded and the native producer/consumer frame
counters matched successively at 1, 2, 3 and 4. The runner returned zero, stderr
was empty, and all three VirGL callback contexts were destroyed. The physical
packet contains every source and output image, capset, command, raw event,
dmesg snapshot and input identity.

## Geometry and measured scope

The unchanged NVIDIA sample selected the physical 720×1280 panel mode with its
existing rotation path. Its default EGL producer surface is 800×480. The probe
uses that surface, scaling each 64×64 source by nearest sampling to 448×448 at
(176,16), surrounded by opaque black. These are distinct dimensions; the packet
does not claim a native-resolution desktop or a photographed panel result.

The independent reviewer reconstructed all 3,072,000 output pixels and 32,768
source pixels from the raw packet with an analytic oracle. All pixels matched.
The two APIs produced identical images, and each readback hash matches the
corresponding event. Output-consumer counters and native display logs provide
API-level presentation evidence. Optical confirmation, guest DRM/Mesa execution,
Wayland/KWin, KDE, input and performance acceptance remain separate gates.

## Reused native components

`tools/p1/native-egloutput.c` uses unchanged MIT-licensed `nvgldemo` source from
NVIDIA L4T 32.3.1 for native DRM/EGLOutput/EGLStream ownership. VirGL remains the
already qualified upstream commit `ca50e008863837e094747a69974dde3ae148aeaa`.
The old native driver, guest kernel, Mesa and applications are unchanged.
Native output is explicit (`--present-egloutput`) and unavailable in a build
without that optional component. Software renderer test mode is rejected for
this physical-output path.

The owner opens the native EGL display. VirGL borrows the same display and owns
only its own contexts and pbuffer. After a native presentation, the adapter
restores the selected EGL API and calls upstream `virgl_renderer_force_ctx_0`,
which invalidates the renderer's cached contexts and forces its callback.
VirGL resources and contexts are destroyed before the native owner shuts down.

The builder reuses the exact qualified private ARM64 EGL/VirGL libraries.
GLES2/3 development headers come from the pinned original ARM64 libgles-dev
package. Architecture-neutral DRM headers come from the signed Ubuntu
authoritative package recorded in the stock-rootfs packet; no amd64 library
is linked into the ARM64 executable. A compile-only compatibility header parses
modern DRM declarations before removing stdbool macros for the unchanged 2019
NVIDIA sample's enum. Original source/header bytes remain intact.

## Identities

| Artifact | Bytes | SHA-256 |
| --- | ---: | --- |
| Physical archive | 142375 | `3cb46db38d3b503d3e79efed9ffb5b7b49930ea6178ff5c01ae4134a72151cc5` |
| ARM64 add-on archive | 209517 | `bfdf873a8154dbe96c9d67e04665d7ad69174295a2655c3d56f2a1b10d8e4944` |
| Executable | 294312 | `da755127c5e052400482cabdc810cb0c59cc4e6c3c04564a35e814cae763c909` |
| Add-on manifest | 43239 | `4a36afbdaf83a83a0b36783b3e626707eaf26a63aa6e5770f8824a5be01e9057` |

`build-receipt.json`, `export-result.json` and `independent-review.json` preserve
the build, physical export and independent validation chains. The v5 builder
passed ARM64 loader resolution, help, explicit software-presentation refusal
and default-build presentation refusal before physical execution. Earlier
build attempts retained missing-header, header-compatibility and static encoder
link diagnostics. A first archive command failed because this minimal host has
no gzip on PATH; the zero-length file was retained. The successful v2 archive
uses the explicit BusyBox gzip applet and contains the same completed test logs.

All physical test paths are in RAM. S27 and the SD configuration were unchanged.
The later separate read-only storage inventory is outside this test packet.
