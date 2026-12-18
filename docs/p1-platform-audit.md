# P1 platform audit: S27 host, network and GPU prerequisites

Audit date: 2026-12-18; updated after native physical GPU qualification and the owner's architecture clarifications. This records the initial platform inventory, source recovery and subsequent bounded tests, not acceptance of P1. The accepted [S27 handoff](P0-PHYSICAL-SHELL-20261218-HANDOFF.md), A slot and SD configuration remain the recovery baseline. The designated root operator performed physical tests; audit/review agents inspected their saved evidence.

## Result

The original host GPU blocker has been resolved on the existing boot. The recovered BSP's `uImage` and `nx-plat.dtimg` match the accepted S27 host byte for byte. Its exact `nvgpu.ko`, matched firmware and private NVIDIA 32.3.1 userspace produced a real native EGL shader/readback pass. See the [physical GPU packet](evidence/p1-userspace-20261218/platform/gpu-physical/README.md), including the preserved initial failure and independent review.

The proposed first accelerated guest path remains standard guest virtio-gpu/Mesa VirGL, an ARM64 upstream virglrenderer backend, and the host's NVIDIA EGL/OpenGL driver. Native EGL and subsequent real upstream VirGL command execution have passed through both GLES 3.2 and desktop GL 4.6; see the [native VirGL packet](evidence/p1-userspace-20261218/platform/virgl-physical/README.md). Guest integration and accelerated guest presentation have not. The [mandatory architecture contract](P1-ARCHITECTURE-CONTRACT.md) requires the original distribution kernel and stock guest packages, and pauses new Switch Wi-Fi-stack development. Minimal kernels remain diagnostic tools. The guest uses virtual Ethernet backed by existing native host networking.

## Accepted state and repository synchronization

Exoboot PR [284](https://github.com/Garyu-tt/exoboot/pull/284) records accepted commit `711f21f972383b73df945f0c9f72648e64b15332`. At the initial synchronization, it was open/draft against `integration/b130-shared-ui-20261217`, whose head was `12c5ad8fd2e63def425c6a6b42ca98fda6c80d8e`. Default `master` was `fbf9cde4ddf26039fd1df3af3aa38d9f5fca9781`. No additional rootfs, virtio-gpu or P1 implementation was identified in the open PR search. Later UI/recovery PRs do not establish guest networking or graphics support. These are inspection-time observations, not live branch assertions.

S27 proves the physical execution of the x86_64 diagnostic Linux kernel and static musl shell through Skrillex. Its visible console is a host fbcon mirror of guest serial output. It does not prove a guest DRM display, a complete dynamic userspace, a network uplink, or GPU rendering. The original guest kernel deliberately disabled block, network, PCI, VirtIO, DRM, input, sound and several general userspace facilities. Those guest changes are a separate P1 workstream.

## Initial physical RAM-host inventory

Primary evidence is [host-inventory.serial](evidence/p1-userspace-20261218/platform/host-inventory.serial), with [host-inventory-receipt.json](evidence/p1-userspace-20261218/platform/host-inventory-receipt.json). The serial slice is 22,561 bytes, SHA-256 `c56738fbdfdd428241117e7be32d0b4489bc4b109eab916a54da7fe0d2a26929`. It is from the existing S27 host boot `6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6`.

| Area | Observed state | Consequence |
| --- | --- | --- |
| Host kernel | AArch64 `4.9.140-l4t #139 SMP PREEMPT Mon May 4 22:31:12 EDT 2026` | Modules must belong to this exact Switch kernel build. |
| Memory | `MemAvailable: 3934012 kB` at inventory time | This is a snapshot, not a KDE memory budget or a performance result. |
| Filesystems | RAM rootfs, proc, sysfs, devtmpfs and configfs | No mounted ARM distribution provides GPU or network userspace. |
| Driver files | `/lib/modules` and `/usr/lib` absent | Kernel configuration alone does not mean modular drivers are present. |
| GPU | `57000000.gpu` platform device exists; no bound driver, no `gk20a` driver directory; no `/dev/nvhost-gpu`, `/dev/nvhost-ctrl-gpu` or `/dev/dri` | GPU rendering is unavailable in this inventory. |
| Other Tegra nodes | `nvmap`, nvhost control, NVDEC, MSENC, NVJPG, TSEC and VIC nodes exist | These do not demonstrate a working Maxwell rendering driver. |
| Firmware | Only `tegra210b01_xusb_firmware` and `tegra21x_xusb_firmware` | GPU and wireless firmware are not available in the RAM host. |
| Network | `tunl0`, `bond0`, `sit0`, `dummy0`, `lo`; no physical WLAN/Ethernet interface | Guest DHCP/DNS/HTTPS cannot be accepted from this snapshot. |

The current SD audit records one FAT32 partition and no ARM Linux rootfs (YodaBR record 1205). Historical November reports mentioning ext4 partitions or `/games` describe an older layout. They must not be used to select or mount present-day block devices.

### Relevant host kernel configuration

The archived [kernel.config](evidence/p0-physical-linux-20261217/l4t49-recovery/kernel.config) is 151,890 bytes, SHA-256 `cd645d598245c45d6d60273442d2f75fe769d8dbfd47dfaa1c46bd82fdd7178a`.

| Purpose | Configuration |
| --- | --- |
| Actual GPU driver selection | `CONFIG_GK20A=m` |
| GPU subfeatures | `CONFIG_TEGRA_GK20A=y`, `CONFIG_TEGRA_GK20A_NVHOST=y`, `CONFIG_GK20A_PMU=y`, `CONFIG_GK20A_DEVFREQ=y` |
| Tegra DRM helper | `CONFIG_DRM_TEGRA_UDRM=m` |
| Alternative DRM drivers | `CONFIG_DRM_NOUVEAU` and `CONFIG_DRM_TEGRA` disabled |
| Existing display/memory support | `CONFIG_TEGRA_DC=y`, `CONFIG_FB_TEGRA=y`, `CONFIG_TEGRA_NVMAP=y`, `CONFIG_DMA_SHARED_BUFFER=y`, `CONFIG_SYNC_FILE=y` |
| Wireless modules | `CONFIG_BRCMFMAC=m`, `CONFIG_BRCMUTIL=m`, PCIe/MSGBUF enabled |
| Possible Linux network backend support | `CONFIG_TUN=y`, `CONFIG_BRIDGE=y`, `CONFIG_NETFILTER=y` |
| Possible USB network functions | configfs ECM/RNDIS/NCM enabled |

`CONFIG_TEGRA_GK20A=y` is a subordinate feature, not proof that the driver is built in. The controlling `CONFIG_GK20A=m` explained the missing driver. The initial inventory above predates the successful native GPU qualification. USB network support does not justify disrupting the active serial recovery transport.

## Exact kernel module recovery

The original FAT rescue archives and recovered stock initramfs did not contain the missing module tree. Instead, the package publisher's history supplied [switch-bsp 5.1.2-32](https://github.com/theofficialgman/l4t-debs/blob/7fa2fcc4b560a814bf70279f24a637e52425c158/pool/jammy/s/switch-bsp/switch-bsp_5.1.2-32_all.deb). The commit date, 2026-05-05 02:42 UTC, follows the kernel build time. Byte identity, rather than the date or release string, establishes the recovered source match.

The [historical package index](https://github.com/theofficialgman/l4t-debs/blob/7fa2fcc4b560a814bf70279f24a637e52425c158/dists/l4t/jammy/binary-arm64/Packages) supplies the expected package digests. Both downloaded packages passed SHA-256 verification. The complete [platform-source-receipt.json](evidence/p1-userspace-20261218/platform/platform-source-receipt.json) records archive members, module metadata and firmware hashes.

| Artifact | Bytes | SHA-256 |
| --- | ---: | --- |
| `switch-bsp_5.1.2-32_all.deb` | 41,665,304 | `c1d27c9ea156e510e47b10cca463b3228e430000d00f7687814c63ef175f6ed2` |
| BSP `uImage`, identical to S27 | 10,359,243 | `db359bbdc26eb593a9ec44a8d02413c62b0801c851c4e609a3c54b7d789cebba` |
| BSP `nx-plat.dtimg`, identical to S27 | 668,726 | `e928da0b79efade1571dde5db855b1a6d84b1ce4ca249db4fff7c42a102420df` |
| BSP `modules.tar.gz` | 5,073,402 | `9ad727c960d601a6e3fac5a2a3b34fff8abfb47ff2907835351028fac1390b85` |
| `nvgpu.ko` | 2,140,040 | `8ec7311330cfa843205d9184b15d2c1c3a3c09adb9c1105273300a54ffc20356` |
| `tegra-udrm.ko` | 18,824 | `c9157878f352f893843f40c42320805125500f110742bc698ec11590db183643` |
| `brcmutil.ko` | 17,936 | `43d16edbcd2361796fb9063697c77d0d530b7d702b19c051edf467e59eea4e29` |
| `brcmfmac.ko` | 323,640 | `c58354b5914ba63814197f2a52f77610ffebb25fddf67ba216ba2a1d4abbf6e9` |

All four modules report `4.9.140-l4t SMP preempt mod_unload modversions aarch64`. `nvgpu`, `tegra-udrm` and `brcmutil` list no module dependencies; `brcmfmac` depends on `brcmutil`. The package also contains the matching kernel `Module.symvers`. Generic Jetson modules with the same `uname -r` are not a substitute for this recovered build.

Files were saved on the existing Linux VM in:

```text
/srv/mirbi/memory/projects/exoboot-skrillex-p1-20261218/platform-source-audit/
  switch-bsp_5.1.2-32_all.deb
  modules.tar.gz
  nvidia-l4t-firmware_32.3.1-20191209225816_arm64.deb
  platform-source-receipt.json
  driver-candidates/modules/{nvgpu,tegra-udrm,brcmutil,brcmfmac}.ko
  driver-candidates/lib/firmware/{gm20b,tegra21x}/
```

The recovery stage extracted package data without running maintainer scripts or installing packages. The physical operator subsequently loaded only the matching `nvgpu.ko` from a separate verified RAM directory. The wireless candidates remain staged data and were not loaded. Preserve the existing bootstack: the recovered package is a source archive, not an installation instruction.

### Firmware and host graphics userspace

The historical `nvidia-bsp-32-3` metapackage selects NVIDIA 32.3.1. Its [firmware package](https://github.com/theofficialgman/l4t-debs/blob/7fa2fcc4b560a814bf70279f24a637e52425c158/pool/main/n/nvidia-l4t-firmware/nvidia-l4t-firmware_32.3.1-20191209225816_arm64.deb) is 980,154 bytes, SHA-256 `95d021027cee9ffdb4b65053fe508e0e06a87f261890dfcd1927cfc423bf13ad`. Its eleven `gm20b` firmware symlinks resolve into `tegra21x`, including `acr_ucode.bin`, PMU, FECS/GPCCS and `NETB_img.bin`. Both names were materialized with identical target bytes inside the isolated candidate directory; the receipt records this explicitly. Firmware initialization and actual native rendering subsequently passed after correcting the newline in the firmware search-path parameter; see the physical packet.

The same package contains generic Broadcom `fw_bcmdhd.bin` and `nvram.txt`. They were not selected for the network candidate. A matching `brcmfmac.ko` does not qualify board-specific firmware/NVRAM or establish an uplink.

A coherent NVIDIA 32.3.1 EGL userspace is available from the same historical index: `nvidia-l4t-core_32.3.1-20191209225816_arm64.deb` (945,368 bytes, SHA-256 `7ce24920c1bf37eea5752967480e68bef637efafd425691ab69ef5b91e208855`) and `nvidia-l4t-3d-core_32.3.1-20191209225816_arm64.deb` (26,860,026 bytes, SHA-256 `9c49573477bde578e9f06a52f3fa230f2a7a2ad42b592abf9e43e9d04387641f`). Both packages were subsequently downloaded, verified and used in the prepared [native EGL probe](../tools/p1/host-egl-probe.md). That build supplies private GLVND dispatch and a matched ARM64 loader/libc runtime and checks the library dependency closure. Physical rendering remains a separate qualification; finding a single `libEGL` file is insufficient.

A separately preserved NVIDIA 32.7.2 source archive already exists at `/srv/mirbi/memory/projects/default-workspace/projects/x1steamos-kernel-port/driver-stage-r26/Jetson-210_Linux_R32.7.2_aarch64.tbz2` (277,097,655 bytes, freshly checked SHA-256 `3165351568f2b6677aceeb7c789bf986d8feb95fdec63eb3989f1c715b1fa795`). Its `packages/nvidia_drivers.tbz2`, 3D-core DEB and Vulkan loader DEB are also retained. They are useful for a separate driver qualification, not evidence that mixed versions will work in the S27 RAM host. [NVIDIA's 32.7.2 release](https://developer.nvidia.com/embedded/linux-tegra-r3272) covers the Tegra210 family, kernel 4.9 and Vulkan 1.2.

## Existing Exoboot components and their limits

| Component | Reusable work | Missing production integration |
| --- | --- | --- |
| [`virtio_net.h`](../exoboot/core/virtio_net.h), [`virtio_net_config.h`](../exoboot/core/virtio_net_config.h) | Modern VirtIO network framing, queue/configuration validation | Headers explicitly restrict use to serialized, quiesced synthetic RAM; no real PCI/MMIO transport, notification or interrupt delivery. |
| [`network_backend.h`](../exoboot/core/network_backend.h), `network_transport.h`, `network_fabric.h` | Backend state, FullMAC observations, framing and ownership/epoch contracts | No physical WLAN driver, firmware loader or working guest forwarding path. |
| [`virtual_media.h`](../exoboot/core/virtual_media.h) | Controller-neutral storage operations | A guest adapter still needs real DMA bounds and guest-memory validation. |
| [`skrillex_ahci.h`](../exoboot/core/skrillex_ahci.h) | An optional polling AHCI bridge | No evidence it is attached in S27; real interrupt delivery and memory-layout qualification remain necessary. |
| [`framebuffer.h`](../exoboot/remote/framebuffer.h) | CPU framebuffer packetization | No accelerated virtual GPU protocol or renderer. |
| `tools/exoboot/meapi_wlan_linux.py` | Read-only observations from a named Linux NetworkManager interface | It cannot create an absent host Wi-Fi interface or supply a network backend by itself. |

Standard virtual devices remain the architecture boundary. Guest Linux should use its existing virtio-net, virtio-blk, virtio-input and virtio-gpu drivers. Host evdev, storage, power-supply, networking and graphics interfaces belong behind replaceable platform backends. These boundaries should also permit other guest operating systems and host platforms; Switch-specific driver code does not belong in the CPU translation layer.

## GPU architecture decision and qualification

[Mesa's VirGL documentation](https://docs.mesa3d.org/drivers/virgl.html) describes guest virtual GPU command translation onto a host OpenGL implementation. This makes an initial virtio-gpu/VirGL backend a plausible match for the existing Tegra NVIDIA EGL/OpenGL stack. Start without host blob resources; preserve separate render, synchronization and scanout operations. A CPU display copy could be an intermediate scanout mechanism while rendering occurs on the GPU, but it must be reported as a copy path and measured separately.

Native EGL can be qualified before constructing a host desktop. [NVIDIA's EGLDevice documentation](https://docs.nvidia.com/jetson/l4t/Tegra%20Linux%20Driver%20Package%20Development%20Guide/graphics_egldevice.html) describes device-backed EGL without X11 and EGLStream/EGLOutput display paths. First prove an offscreen render/readback with NVIDIA renderer identity and real command execution; then qualify context sharing, fences and display presentation. An EGL version string alone does not establish those capabilities.

Venus is a research path, not the initial assumption. [Mesa's Venus requirements](https://docs.mesa3d.org/drivers/venus.html) include Vulkan and external-memory capabilities plus virtio-gpu blob, host-visible and context support; its documented tested NVIDIA proprietary driver is much newer than L4T 32.x. [QEMU's current virtio-gpu documentation](https://www.qemu.org/docs/master/system/devices/virtio/virtio-gpu.html) distinguishes the VirGL path from its blob/Vulkan configuration and documents a newer host-kernel requirement for that QEMU path. This does not prove that every custom backend is impossible on Linux 4.9; it does rule out assuming that Vulkan 1.2 alone makes Venus usable.

Historical physical reports are retained under `/srv/mirbi/memory/projects/default-workspace/projects/x1steamos-kernel-port/`: R25/R27/R28/R30/R31/R34 recorded native NVIDIA rendering, offscreen compute/graphics and selected translated-application experiments in November. R30 also recorded rejected imports of all six advertised tiled DMA-BUF modifiers; R27 recorded a mixed-version Wayland WSI failure. These are useful prior observations. They neither qualify current S27 library compatibility nor prove accelerated rendering in a complete Skrillex x86_64 guest. Do not repeat those experiments without using their logs to choose the missing qualification.

## Network architecture and remaining tests

The portable guest boundary is virtual Ethernet. A host backend may use userspace NAT or TAP/bridge with an existing host uplink; [QEMU's network documentation](https://www.qemu.org/docs/master/system/devices/net.html) provides an existing model for standard guest NICs with userspace or TAP backends. The owner has explicitly paused development of a new Switch Wi-Fi stack. Reuse native ARM64 networking and do not transplant a physical Switch Wi-Fi driver into x86 Linux. Userspace NAT also avoids requiring the wireless device to act as an Ethernet bridge. A working uplink has not yet been demonstrated in this RAM-host session.

The exact next steps are:

1. Preserve the completed native EGL and VirGL packets and integrate the standard guest GPU transport against that verified renderer. Avoid replacing an already working physical driver.
2. Complete standard virtual Ethernet against an existing native host backend. Test DHCP, DNS, HTTPS and a real repository package download end to end when the host uplink is available; do not resume the paused physical Wi-Fi workstream.
3. Add an original distribution-kernel/image boot gate alongside diagnostic kernels. Correct translator or virtual-platform failures without modifying the guest's kernel or packages.
4. Implement standard guest GPU transport against the qualified renderer, then exercise a stock guest graphics application, display and input before Plasma. Collect frame presentation, CPU/GPU usage and memory data; reject llvmpipe/softpipe/lavapipe as evidence of hardware rendering.

At this checkpoint, package identity, physical GPU-module initialization and native hardware EGL rendering are verified. Physical S28 also confirms the separately recorded dynamic userspace probes. Stock distribution-kernel boot, end-to-end guest networking, accelerated guest graphics and KDE Plasma remain unverified. Keep these acceptance scopes distinct and preserve the accepted S27 baseline.
