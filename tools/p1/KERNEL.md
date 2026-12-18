# Diagnostic P1 userspace kernel

This reduced kernel is a fault-localization tool. It is not the final P1
operating environment. The [architecture contract](../../docs/P1-ARCHITECTURE-CONTRACT.md)
requires the selected distribution's original kernel and standard packages;
successful runs here must be followed by that stock-kernel acceptance gate.

`build-userspace-kernel.py` starts from the preserved S27 Linux 6.12.117
configuration and applies `linux-userspace.config` in a fresh output directory.
It reads the original source/toolchain and never replaces an accepted S27 file,
installs a kernel, mounts an SD partition or changes boot configuration.

The fragment adds tmpfs/shared memory, common process event interfaces, local and
IPv4 sockets, ext4 and built-in VirtIO MMIO/block/net drivers. A compiled driver
does not establish that its corresponding virtual device/backend exists. The
existing Skrillex replay backend supports VirtIO-blk; network and GPU transports
remain separate implementation and acceptance gates. No physical Switch driver
is placed in the x86 guest.

## Reproduce with the retained inputs

```sh
project=/srv/mirbi/memory/projects/exoboot-skrillex-b130-20261217-cab492
tiny="$project/p0-tiny-linux-6.12.117"
sdk=/srv/mirbi/memory/projects/exoboot-visual-20261217-3eb8805d/exodus-build/host-deps
python3 tools/p1/build-userspace-kernel.py \
  --source "$tiny/linux-source-6.12" \
  --baseline "$tiny/build-1/.config" \
  --compiler "$tiny/bin/cc" \
  --kernel-tools "$tiny/tools" \
  --host-deps "$sdk" \
  --source-provenance "$tiny/evidence/source-provenance.json" \
  --output /srv/mirbi/memory/projects/p1-a6a743/kernel-new \
  --jobs 2
```

Use the exact original baseline identified in `build-result.json` if the retained
directory layout differs. The recipe rejects a baseline hash mismatch and any
configuration request that `olddefconfig` cannot satisfy. It checks retained
console/timer requirements and all recorded inputs again after compilation.
The output directory must not already exist. Build failure logs are retained.

The first P1 kernel is 2,413,568 bytes, SHA256
`de3590204d4c20df8b56aed4d4d01b9aa2d83bc467e250d3e59d770a383d0e59`.
Its complete configuration, build receipt and compressed build logs are under
`docs/evidence/p1-userspace-20261218/kernel/`. Guest release is
`6.12.117-skrillex-p1`. A single build is recorded; byte-for-byte reproduction of
this kernel has not yet been claimed.

The dynamic userspace probe and complete Alpine base image booted under QEMU
with this kernel. The Alpine evidence is recorded separately under
`docs/evidence/p1-alpine-20261218/metadata/alpine-rootfs-03/qemu-p1/`.
Physical S28 deliberately retains the smaller S27 kernel to isolate the new
SYSRET/page-fault fix and dynamic userspace image. A physical P1-kernel run is a
separate result, not implied by S28 or QEMU.
