# Does adding a Venus capset enable Vulkan on this endpoint?

**No.** Even when a test renderer advertises ID 4 and its dummy data reaches the caller, this device rejects the matching context selector. It also lacks the blob commands and host-visible shared memory region tested here. These are independent of which Vulkan driver runs on the host.

## Reproduce offline

Use two existing local repositories containing the revisions in `result.json`. On x86-64 Linux, use Python 3, Git, GCC, Clang with UBSan, the AArch64 GNU static toolchain, QEMU user mode and Linux VirtIO GPU UAPI headers for both targets. Run from a writable copy of this directory.

```sh
python3 -IB run.py "$SKRILLEX" "$EXOBOOT" > repeat.json
cmp result.json repeat.json
```

The runner pins one CPU at nice 19, extracts named files from local Git archives to a temporary directory, and runs no repository build scripts. All 14 selected Skrillex files at `c84b347` match the G08 revision `1976810` byte for byte. The probe compiles five original device and machine units with the existing split-ring fixture and callback double from `tests/virtio_gpu_regression.c`. Its existing test main is never called. Both native builds and an AArch64 build under QEMU Cortex-A57 had identical probe stdout. No renderer library, graphics device, guest OS or private log was used.

## Paired experiment

The first configuration exposes IDs 1 and 2 as in the actual adapter. The second adds ID 4 with a **synthetic** maximum version of 1 and sixteen marker bytes. Those bytes only test transport. Neither the marker nor the version models a real Venus implementation.

| Probe | Legacy double | Double with extra ID 4 |
|---|---|---|
| Enumerated capset IDs | 1, 2 | 1, 2, 4 |
| GET_CAPSET for 4, version 0 | 0x1205 | 0x1205 |
| GET_CAPSET for 4, version 1 | 0x1205 | 16 expected bytes |
| CTX_CREATE with context_init 4 | 0x1205 | 0x1205 |
| CREATE_BLOB, MAP_BLOB, UNMAP_BLOB, SET_SCANOUT_BLOB | 0x1200 each | 0x1200 each |
| Fence with ring flag, ring index or both | 0x1205 each | 0x1205 each |
| Legacy submission after errors | fence 250 echoed | fence 250 echoed |

Both devices expose only VIRGL and VERSION_1. Negotiation clears FEATURES_OK when RESOURCE_BLOB, CONTEXT_INIT or both are added. Selecting HOST_VISIBLE returns all ones in both halves of SHM_LEN. Separate initialization controls reject a sole ID 4 and an extra ID 4 with maximum version zero. IDs 1, 2, 4 with a nonzero maximum initialize successfully.

Queue requests for unnegotiated operations are intentional negative tests after a fresh legacy negotiation. A driver could stop at feature discovery. The independent map, unmap and scanout probes use an ordinary resource after blob creation was refused. They establish the current dispatch response, without exercising a successful blob lifecycle. The test checks a 24-byte error header, untouched response tail, unchanged callback state, zero additional copy and fence-wait counts, and one counted rejection. Code 0x1205 means invalid parameter. Code 0x1200 means unspecified error and needs the source inspection below to attribute it to missing command handlers.

## Source boundaries

- Exoboot `tools/p1/build_host_virgl_probe.py` contains `-Dvenus=false` and `-Ddrm-renderers=[]`. This file matches between the earlier builder `b594cfb` and `d55e77e`. Both versions of `tools/p1/build_integrated_native_runtime_v2.py` select the probe's `libvirglrenderer.so.1`. The latter scripts differ. Reviewing these inputs does not attest a deployed binary.
- Skrillex `tools/linux/replay_gpu.c` lines 42–76 use EGL and GL or GLES. `tools/virgl/virtio_gpu_virgl.c` lines 135–159 and 310–315 enumerate IDs 1 and 2 and use legacy context creation. These two source files were inspected, outside the synthetic executable.
- `source/virtio_gpu.c` lines 364–373 require ID 1 and nonzero maximum versions. Lines 590 and 604–638 restrict header flags, version zero and the context selector. Blob opcodes have no handler in the control dispatcher ending at line 761. Lines 843–848 offer VIRGL only. `source/virtio_mmio.c` lines 281 and 318 implement no shared-memory window. Existing backing copies do not furnish a persistent host-visible mapping.

## What the public run establishes

Exoboot's G08 closure records Xorg readiness, an authenticated client, 3,174 GPU commands, 3,170 fences and 1,564 resource frames. It leaves guest 3D, client attribution, KDE and panel verification open. The frame count cannot establish application FPS or Vulkan support.

Keep the GL path available while testing a prospective P2 independently. Verify native host Vulkan first. Then test a real capability payload and selected context, bounded memory mapping with ownership, visibility and reset checks, and synchronized guest work with a known result. Verify presentation separately by matching a client-generated change to a displayed frame. The negative opcode matrix describes this endpoint and does not specify which optional features every Vulkan implementation must use.
