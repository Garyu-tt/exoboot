# Armada on Switch — Mesa source audit

**The transferable work is in the tests for synchronization, resource lifetime and copies.** Exoboot selects NVIDIA EGL. Skrillex sends VirGL commands. None of the 64 Switch Mesa patches directly changes either component or the Ubuntu guest.

## What the sources establish

[Armada 8c71a6a5](https://github.com/ETCHDEV/armada/tree/8c71a6a5cefb5712406d1298152187daef892104/devices/nintendo-switch) pins Mesa 26.3.1 and Fedora `mesa-26.3.1-1.fc46` packaging for a Fedora 44 target. [mesa.csv](mesa.csv) lists every Switch diff, its local SHA-256, the pinned file, the declared original commit and a review note. Links identify sources. This review used local text only.

* `devices/nintendo-switch/build-packages.sh:11–37` stages all 64 on top of 29 shared patches, targeting ARMv8-A+CRC and Cortex-A57. `packages/build-local.sh:15–20,67–78` passes the overrides. `packages/mesa/BASE.env:1–4` pins the tarball digest. `packages/mesa/build.sh:17–20,51–90` inserts RPM patch tags, **9030–9093 for Switch under C sorting**, and requests six RPMs including DRI and Vulkan. The separate Flatpak builds select Freedreno (`build.sh:115–144`, `turnip-flatpak.sh:5`).
* The Switch image replaces already-installed names only when local RPMs exist (`devices/nintendo-switch/build.sh:32–44`). Actual Fedora spec options, patch application, RPM contents and active drivers remain unverified. Of 96 successive changes to the same file, three have different adjacent index IDs. Check 1031→1045 on `nvc0_miptree.c` and 1045→1048→1072 on `nvc0_surface.c` against the prepared tree. A mismatch alone cannot establish failure.
* The OLED port reports rendering corruption from excluded changes (`packages/mesa/PATCHES.md:3–8` inside the device tree). Missing numbers are 1032–33, 1051–58 and 1068. Assigning causes by gap would be speculative. **Present** are NV50 IR 1027–30, NAK 1060–63, compression policy 1031, NVK compression 1066 and fast clears 1067. Check image atomics, packed halves, fragment W, predication and FP64 comparisons. Pair 1062 with UBO promotion 1069. The 1063 scheduler report includes increased register use and spills (lines 47–62).

## What matters on GM20B

| Area | Source finding and test consequence |
|---|---|
| Sharing | 1007–11 cover plane ownership, GEM handle and descriptor closure, modifiers and per-plane offsets. Test repeated create/import/destroy with shared FDs and nonzero offsets. 1031 and 1045 can copy every mip level when private storage becomes exportable. Verify both contexts see updates after migration. |
| Ordering | 1034–36 give contexts separate channels but order selected submissions. The first draw after flush still kicks. 1040 skips empty work while flushing requested fences. **1035:83–89,414–426** describes an allocation failure that can leave a pending read untracked. 1044:128–141 retires lost work too. Check reset status and expected data in addition to fence completion. |
| Coherence | 1015 keeps compute resources fenced across rollover. 1026 invalidates stale samples after CPU writes. 1037 writes back GPU L2 on legacy GM20B. 1038 and 1042–43 distinguish coherent pushbuffers from write-combined scratch. 1045:336–359 requires Nouveau ≥1.4.5 and successful VM_INIT for VM_BIND/EXEC. This path waits on timeline points and imports shared DMA-BUF dependencies (1045:129–138,220–222,733–803). Linux-NX version alone cannot establish activation. |
| Memory | 1039 limits reusable objects to 64 entries, 1 MiB each and 8 MiB total per device. With all four scratch slots populated, 1041 changes nominal command plus scratch capacity from 10 to **72 MiB per context** (8 × 1 + 4 × 16). Actual residency needs measurement. 1014 trades copies for waits. 1047 merges overlapping client uploads. |
| Vulkan | 1066:313–315 requires Nouveau ≥1.4.4 for GM20B compression, with 64 KiB alignment and memory/format exclusions. 1067 needs compatible ZBC methods. 1070–71 can avoid a linear PRIME blit across separate render/display nodes. The platform or host1x check leaves `supports_scanout=false` (1071:40–64). Verify modifier, stride, offsets, actual copies and scanout separately. 1075 permits loading while retaining zero conformance version. |

For an Armada qualification, match RPM and loaded driver build IDs to the prepared sources. Record the GL renderer and backing GPU or Vulkan driver and physical device. Distinguish successful Nouveau EXEC submissions from legacy GEM_PUSHBUF on the same process, then check completion, pixel identity, resets and handle counts over repeated frame reuse. A platform match or a successful NVK enumeration alone cannot prove presentation.

## Application to Exoboot and Skrillex

Exoboot `tools/p1/build_integrated_native_runtime_v2.py:391,550–559,770` selects NVIDIA EGL and NvGLDemo. `native-virgl-presenter.c:182–187,216–245,342–365` imports a GL texture as an EGLImage, waits for producer and compositor fences and checks stream consumption. Neither DMA-BUF export nor end-to-end zero-copy follows from this path.

Skrillex `source/virtio_gpu.c:245–290,655–671` validates all attached backing, copies it into private shadows and publishes it back after successful completion, including query results. For B attached bytes a successful SUBMIT_3D copies **2B** in this layer alone. `tools/virgl/virtio_gpu_virgl.c:258–283` waits for a renderer fence. Deferring this work until display flush would change guest-visible completion and storage lifetime.

First compare copy bytes and fence waits (`tools/linux/replay_gpu.c:104–122`) with optional successful nonempty submit deltas (`replay.c:147–155`), an identified guest renderer and matching output. A guest submit is neither a DRM ioctl count nor proof of a particular accelerated application. Armada's patch 1045:97–108 reports remaining GLES failures on both paths. The port reports OLED testing only and occasional startup GPU traps (`KNOWN-ISSUES.md:3–4,35–36`).

Recheck with `python3 -IB check_mesa.py /path/to/armada` from this folder. It compares exact patch sets, declared origins, diff counts and index continuity. Review notes are human assessments. No build, driver execution or hardware validation was performed.
