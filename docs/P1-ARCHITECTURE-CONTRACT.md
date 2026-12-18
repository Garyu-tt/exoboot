# P1 architecture contract: standard guests and native host backends

Owner requirements recorded on 2026-12-18. This contract governs the ongoing
Skrillex × Exoboot P1 implementation and supersedes earlier suggestions to
develop a Switch Wi-Fi stack or make a diagnostic guest configuration a
required production environment.

## Acceptance target

A physical Nintendo Switch Lite must boot a standard x86_64 Linux
distribution, run KDE Plasma with working network and interactive input, and
demonstrate hardware rendering on the Tegra X1 GPU. Acceptance needs the
original distribution kernel, normal distribution packages, reproducible
instructions, raw test records and an actual-device video. Host or emulator
tests alone do not meet this target.

The guest must not depend on a Skrillex Linux fork or patched libc, systemd,
Mesa, KDE or applications. When an unchanged guest fails, repair the CPU
translation, virtual hardware or host backend responsible for the failure.
Ordinary supported installation/configuration, stock initramfs generation and
standard drivers are permitted; changes to guest source code to accommodate
the implementation are not part of the operating contract. The same principle
applies to future Windows and other guests.

## Boundaries

| Layer | Responsibility |
| --- | --- |
| Skrillex CPU translation | Correct architectural execution and architectural exceptions, independent of the guest OS and physical board. |
| Virtual platform | Standard device discovery, memory/DMA access, queues, interrupts and device protocols. The guest uses existing standard drivers. |
| Exoboot and host adapters | Boot, recovery, backend selection and platform integration. Switch details stay here or in the existing host hardware drivers. |
| Existing native backend | Perform networking, storage, input, audio, power and graphics operations through existing host facilities where available. |
| Guest distribution | Original kernel and standard packages; no special application or library build is required to hide an implementation defect. |

The initial device choices are standard VirtIO interfaces where practical:
Ethernet, block, input and GPU. These interfaces are not specific to Switch
or Linux. Backend availability and actual capabilities must be established
individually; a configured interface is not a passed end-to-end test.

## Network direction

Development of a new Nintendo Switch Wi-Fi stack is paused. The guest sees
a standard virtual Ethernet interface backed by existing native ARM64 host
networking. Radio firmware, association and physical driver development are
not the P1 workstream. Userspace networking or a TAP backend can reuse the
host network stack without adding an x86 physical Wi-Fi driver.

The preserved original wireless modules/firmware have now been reused on
the RAM host: `wlan0` exists and original ARM64 wpa_supplicant answers through
its standard nl80211 control interface. The empty-profile control remains
disconnected; no credentials were handled. See the
[native host network packet](evidence/p1-native-network-20261218/README.md).
Association, host uplink and physical guest DHCP/DNS/HTTPS/repository downloads
remain acceptance items.

## Graphics direction

Reuse an existing native hardware driver and an established virtual GPU
protocol. The first qualified native backend is NVIDIA 32.3.1 EGL/OpenGL on
the current ARM64 L4T host. The next integration candidate is upstream
virglrenderer behind standard virtio-gpu and the guest's stock Mesa driver.
See [the source comparison](p1-mesa-switch-backend-assessment.md) for the
Horizon/libnx and Windows WDDM Mesa projects requested by the owner.

Do not introduce a guest Mesa fork or emulate the physical Tegra GPU for
this path. Rendering, completion/fences and display presentation are separate
contracts. A CPU scanout copy, if temporarily used, must be disclosed and
measured separately from GPU rendering. llvmpipe, softpipe and lavapipe are
software controls, never hardware-acceleration evidence.

## Diagnostics and evidence

The small `6.12.117-skrillex-p0` and `6.12.117-skrillex-p1` kernels and custom
probe initramfs are diagnostic instruments. Their successful runs establish
only the behavior actually exercised. They do not satisfy the original
distribution-kernel requirement. Preserve them for fault localization and
recovery while adding a stock-kernel/image boot gate.

Temporary diagnostic changes may isolate failures, but must not become
production prerequisites. Record the original failing instruction/state,
fix the responsible implementation, add a focused regression, and replay
the unchanged guest artifact. Record hashes and source identities for both
the failure and successful continuation.

Accepted S27, the A slot and the existing SD configuration remain the
recovery baseline. Use isolated branches, build directories and RAM-host
test directories; preserve other agents' changes and failed attempts.

## Confirmed checkpoint and open work

| Checkpoint | Evidence and scope |
| --- | --- |
| Physical S27 | Accepted diagnostic x86_64 Linux shell; see [handoff](P0-PHYSICAL-SHELL-20261218-HANDOFF.md). |
| Physical S28 | Dynamic musl ELF, files, memory protection, fork/exec/wait, threads/TLS and futex exercised on Switch; [packet](evidence/p1-userspace-20261218/physical-s28/README.md). |
| Hosted unchanged Alpine userspace | Stock release files, BusyBox, musl and apk preserved; translation failures and continuations retained under `docs/evidence/p1-alpine-20261218/`. This uses a diagnostic kernel. |
| Physical S29 | Original Alpine dynamic shell/APK database and standard VirtIO block read/write/sync/remount pass on Switch; [packet](evidence/p1-userspace-20261218/physical-s29/). The kernel remains a diagnostic instrument. |
| Original distribution kernel | Original Ubuntu 6.8.0-151 reaches `/init`, original Alpine APK and dynamic shell through Skrillex in the hosted reference; both W+X audits pass. [Packet](evidence/p1-stock-ubuntu-20261218/NATIVE_LOADER_STOCK_INIT.md). Physical stock-kernel/full-Ubuntu acceptance remains separate. |
| Physical S30 in progress | The same original Ubuntu kernel is executing on Switch with the qualified native NVIDIA presenter and standard VirtIO-GPU candidate. The [first running snapshot](evidence/p1-stock-gpu-20261218/physical-s30/README.md) preserves launch/progress evidence; guest `/init`, driver binding and final acceptance are not established by that prefix. |
| Stock KDE software control | Original Ubuntu packages run Plasma Wayland, visible Konsole/Dolphin and a real virtual-keyboard nonce in QEMU; [packet](evidence/p1-stock-ubuntu-20261218/PLASMA_SOFTWARE_CONTROL.md). Renderer is llvmpipe; no physical acceleration is claimed. |
| Native physical GPU presentation | Production EGLImage/GPU composition/EGLStream path passes 16 physical 720×1280 frame controls and an independent exact 14,745,600-pixel oracle; [packet](evidence/p1-native-presenter-20261218/README.md). Guest rendering and optical observation remain separate. |
| Native physical VirGL | Unmodified upstream renderer executes real command streams through NVIDIA GLES 3.2 and desktop GL 4.6; [packet](evidence/p1-userspace-20261218/platform/virgl-physical/README.md). Standard guest GPU transport remains a separate gate. |
| P1 completion | Not yet achieved: physical stock distribution boot, guest networking, guest graphics/input, KDE, performance/memory measurements and actual-device video remain outstanding. |
