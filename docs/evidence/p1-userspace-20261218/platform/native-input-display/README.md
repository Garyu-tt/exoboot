# Physical native input and display backend reuse

The physical Switch Lite RAM host loaded the unchanged, S27-matched
`joycon-serdev.ko` and `tegra-udrm.ko` (`modeset=1`). Both module loads returned
zero. The native Joy-Con serial driver completed its asynchronous handshake;
the final input inventory exposes the Switch Lite gamepad at event6 and its
IMU at event7. The existing native touchscreen remains at event3.

The original NVIDIA 32.3.1 `gears` executable then opened the existing native
EGLDevice/EGLOutput path, selected the 720×1280 panel mode and ran its requested
five-second demo. It exited zero with empty stderr. Its own displayed FPS
counter was 60.400002. The upstream program divides by whole elapsed seconds;
this is a coarse native-demo counter, not a KDE or guest performance result.
No photograph/video or user input events were captured in this packet.

All operations were additive RAM-host preparation. No physical driver source,
guest kernel, libc or Mesa was patched. The final mount snapshot contains only
RAM rootfs, proc, sysfs, devtmpfs and configfs. Accepted S27 and the SD setup
remain unchanged.

`nativeio-physical-01.tgz` is 79154 bytes, SHA-256
`c1ac3c3ee3eb3112d9218cdce23d8e3a66b0839b8e90420a9e2f5ff16d444926`.
It preserves 27 regular files: module/demo manifests, load status/stdout/stderr,
input inventories, dmesg before/after, boot identity, mount state and demo logs.
`export-result.json` records the exact serial export without opening a second
port. `prepare-nativeio.py` is the executed packaging recipe.

The independent review verifies original module ELF/vermagic/hash data, all
prepared archive entries, physical log continuity, the async input-device
appearance, the native display activity and the measured scope limitations.
The initial immediate input inventory still lacks the gamepad because the
probe had not yet completed; it is retained alongside the final inventory.
DRM minor-zero initialization appears in dmesg. This packet does not itself
include a `/dev/dri` node listing, and does not claim guest VirtIO-input event
handling, optical output, a guest GPU, Wayland or KDE.
