# Physical VirtIO-GPU transport to native NVIDIA VirGL

On the same physical Switch Lite boot as S29, the standard VirtIO-GPU transport
harness completed against the qualified native NVIDIA EGL backend and unchanged
upstream VirGL 1.3.0. Both GLES 3.2 and OpenGL 4.6 paths returned status zero.
This tests real descriptor processing, the GPU command interface, native shader
execution and fenced DMA copyback. It does not execute a guest kernel or Mesa.

Each run negotiated device 16 through modern VirtIO-MMIO and completed 29 commands
with 25 renderer fences. The returned legacy VirGL capsets matched the earlier
native backend byte for byte. Two frames each produced a clear and a red/green
triangle; every returned pixel and a partial rectangular transfer were checked.
Five successful context creations matched five destructions per API.

`independent-review.json` reconstructs all 32768 main-image pixels, 64 partial
pixels, eight command headers and four returned capsets from the raw archive.
The reviewer also compared the build-source archive against the immutable source
commit, and checked the executable, launcher and runtime manifest hashes.

| Input or result | SHA-256 |
| --- | --- |
| Raw archive, 86794 bytes | `f95e298b202946ea79f41ad949de92cb1b59cfd3a3b6603cd3d6c315bac5fb75` |
| Native harness executable | `abc47f6c8e3727248dff590da96525c530654845eb5a418e514d014727cd8210` |
| Add-on manifest | `f9418510a4140659521b32e7431cf86d387b17c0756f602dac2ee64c23bccda0` |
| Qualified EGL manifest | `291a18b933acdbf02c42d598e1116c8f2f7517a5ea991c2b887efe6048850c9d` |
| Qualified VirGL manifest | `b3a19ac28524ccdde20dd3fbfa3cc38fdc159139179967923ae0306074ba1f87` |

Skrillex GPU source is `a9dc6010c4b004cd0b54e7ebb866e027fa121c0a`.
The packet retains raw stdout/stderr, fence events, capsets, submissions, pixels,
dmesg, boot identity, module state, mount state and exact input manifests.
`export-result.json` records the verified serial export through the existing
single capture session. No second serial port or physical rerun was used by the
independent reviewer.

The physical scope is a native transport harness. Guest Linux DRM/Mesa,
scanout, Wayland/KWin, KDE, interaction, FPS, GPU load and power remain separate
gates. No SD filesystem was mounted or changed during these tests. S27 remained
available unchanged.
