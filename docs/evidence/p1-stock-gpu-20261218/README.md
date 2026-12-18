# Original Ubuntu VirtIO GPU module diagnostic

## Confirmed result

QEMU TCG booted the original Ubuntu `6.8.0-151-generic` kernel and loaded its
unchanged `virtio_dma_buf.ko` and `virtio-gpu.ko` through the original Alpine
BusyBox `insmod`. Both calls returned zero. The standard driver bound to a
modern VirtIO-MMIO GPU, and the guest created `/dev/dri/card0` and
`/dev/dri/renderD128`. The control reached the original Alpine shell in
15.06 seconds before the supervisor deliberately terminated QEMU.

This qualifies the immutable kernel/module/probe combination in QEMU. QEMU used
a **non-3D** GPU: the driver logged `-virgl`, zero capsets and one scanout.
A render node alone does not demonstrate acceleration. This control does not
qualify Skrillex execution, the physical Switch, guest rendering, presentation,
or a complete distribution boot.

The exact result is [qemu-mmio-01/result.json](qemu-mmio-01/result.json), with
unmodified [serial.log](qemu-mmio-01/serial.log) and
[runner.log](qemu-mmio-01/runner.log). QEMU's process exit zero is a supervised
termination result, **not** a guest shutdown claim.

## Preserved inputs

| Input | Bytes | SHA-256 |
| --- | ---: | --- |
| Original Ubuntu vmlinuz | 15,128,968 | `fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be` |
| Original Ubuntu module .deb | 39,393,472 | `b1784b7a049c8b1841bcb464bb2b8d101a0c265bf2263059d815bef1f4aed91a` |
| Original Alpine minirootfs | 3,722,961 | `b1382140c8e6c1b83d2aa7a1e2f1ea96d049110e9e75f79ea64af63ec0fa5a53` |
| Diagnostic initramfs | 3,896,968 | `59db46916350196baffae6510a08729935d31a92ac48a980bfb4c41894df7550` |
| Uncompressed CPIO | 8,985,600 | `85f563fcb97a1bbb1d412dad8fcd474f11509fc546088a1dbfa1d0a11ad909bc` |

The original kernel download and package provenance were already recorded in
[the stock Ubuntu packet](../p1-stock-ubuntu-20261218/README.md). Their primary
package URLs are:

- [Original Ubuntu signed kernel package](https://archive.ubuntu.com/ubuntu/pool/main/l/linux-signed/linux-image-6.8.0-151-generic_6.8.0-151.151_amd64.deb).
- [Original matching Ubuntu module package](https://archive.ubuntu.com/ubuntu/pool/main/l/linux/linux-modules-6.8.0-151-generic_6.8.0-151.151_amd64.deb).

The earlier acquisition packet records HTTPS and pinned/index SHA checks; it
does not claim a separately verified Release GPG signature. No new download
or package trust claim is introduced here.

Only the original module compression is removed. ELF contents, versioning,
and PKCS#7 signatures remain intact:

| Load order | Original signed ELF bytes | SHA-256 | Dependency |
| --- | ---: | --- | --- |
| `virtio_dma_buf.ko` | 9,185 | `3f40e2d987a37e239a680bf74b075882b4fa0a061749648dc97a089c6c333cc1` | None |
| `virtio-gpu.ko` | 224,009 | `629242529fd5e8ae630ca6a07c99e81c0aeb5de06f1ce677efdbe007f3879ef5` | `virtio_dma_buf` |

Both report `6.8.0-151-generic SMP preempt mod_unload modversions`.
The original kernel already has VirtIO/MMIO, DMA shared buffers, DRM/KMS and
GEM shmem support built in. There is no custom kernel or guest library rebuild,
module stripping, force loading, or distribution executable patch.

All **520 original Alpine entries** retain their contents or symlink targets,
mode, owner, group, and mtime. The separate diagnostic overlay adds `/init`,
accepted S27 rescue BusyBox, two modules, their checksum list, and console nodes.
[inspect-preservation.py](inspect-preservation.py) independently parses the
generated CPIO without importing the builder and compares every original
archive member; its result is [preservation.json](preservation.json).
The complete image inventory is [image/manifest.json](image/manifest.json).

## Reproduce the image

Use the repository's [make-stock-gpu-probe.py](../../../tools/p1/make-stock-gpu-probe.py)
beside the unchanged `make-alpine-rootfs.py`. The builder only reads source
archives and writes a new output directory; it does not install packages,
mount filesystems, load host modules or operate a device.

The exact invocation and source hashes are in
[build-command.json](build-command.json). With the preserved VM inputs:

```sh
p1_inputs=/srv/mirbi/memory/projects/p1-a6a743
python3 tools/p1/make-stock-gpu-probe.py \
  --kernel "$p1_inputs/stock-ubuntu-6.8.0-151/package-root/boot/vmlinuz-6.8.0-151-generic" \
  --modules-deb "$p1_inputs/stock-ubuntu-6.8.0-151/module-inspection/linux-modules-6.8.0-151-generic_6.8.0-151.151_amd64.deb" \
  --rootfs "$p1_inputs/alpine-input/alpine-minirootfs-3.25.1-x86_64.tar.gz" \
  --rescue-busybox /srv/mirbi/memory/projects/exoboot-skrillex-b130-20261217-cab492/p0-musl-repro-95a3/busybox-x86_64-musl \
  --nonce fefe3f0326dd25d039414c1ab922d3ee \
  /new/output/directory
```

Required host utilities are Python 3, `dpkg-deb`, `zstd`, and `modinfo`.
The builder pins every input and refuses an existing output directory.
[build.stdout](build.stdout) and empty [build.stderr](build.stderr) preserve the
successful build result.

## QEMU control

[run-qemu-mmio-01.py](run-qemu-mmio-01.py) records the exact command, tool hashes,
environment, ordered nonce markers, and completion boundary. It uses the
existing QEMU 10.0.13 runtime. Selecting its existing `QEMU_MODULE_DIR` makes
the stock `virtio-gpu-device` backend available; no QEMU package was replaced.

The control uses microvm with the original kernel loader
(`x-option-roms=on`), modern MMIO, one GPU, no networking and no host display.
Optional ring features are disabled to match the initial bounded transport.
QEMU adds `virtio_mmio.device=512@0xfeb00e00:12` to the guest command line.

The guest checks the exact kernel release and module hashes, loads the
dependency before the GPU driver, observes actual sysfs driver binding and DRM
character devices, then records features, connector data and dmesg.
Its success marker is:

```text
P1GPU-DRIVER-PASS:fefe3f0326dd25d039414c1ab922d3ee
```

Linux emits negotiated VirtIO feature bits from bit zero upward, so the first
character of the features file identifies VIRGL. This does not substitute for
a rendering test. The primary Linux 6.8 implementations are
[virtio.c](https://github.com/torvalds/linux/blob/v6.8/drivers/virtio/virtio.c)
and [virtgpu_kms.c](https://github.com/torvalds/linux/blob/v6.8/drivers/gpu/drm/virtio/virtgpu_kms.c).

## Physical follow-up boundary

Kernel plus probe total **19,025,936 bytes**. The kernel is obtained separately
from its pinned original package; this packet does not duplicate it in git.
The image can be staged in a fresh RAM-only S30 directory with the qualified
optional ARM64 GPU runner. That runner maps GPU device 16 at
`0xf0003000`, 512 bytes, IRQ 9; its command-line integration supplies the
matching standard MMIO discovery parameter.

Physical execution belongs to the coordinating operator. This packet contains
no physical launch, transfer-queue command, SD operation, or acceptance claim.
A stock driver bind on Skrillex, stock Mesa command submission, real rendering,
display presentation and optical evidence remain separate gates.
