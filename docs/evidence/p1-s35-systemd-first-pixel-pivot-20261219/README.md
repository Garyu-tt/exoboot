# S35: original Ubuntu systemd progress and first-pixel diagnostic pivot

## Observed physical result

The single native09 run on the Nintendo Switch Lite started at 2026-12-19
13:42:15 UTC. The original Ubuntu root on vda mounted read-only and the normal
initramfs completed. Main systemd 255.4-1ubuntu8.19 then identified x86-64,
printed **Welcome to Ubuntu 24.04.5 LTS**, set the hostname and installed its
transient machine-id. These messages follow the point at which S34 stopped on
the address-size LEA instruction. The eight separately qualified physical
CPU controls, including LEA, remain in the native09 physical packet.

The owner deliberately ended S35 at **16:04:13 UTC, raw status 143**, after the
user prioritized a guest-generated image on the physical panel. A fresh
boot/PID/starttime/argv check preceded the single TERM. Command 0151 then
observed all four registered owners absent and the exact completion record.
This was an operator-directed diagnostic pivot, not a new CPU failure.

The last complete progress snapshot is **4,561,628,552 retired instructions /
566,086 calls**, with final=0. TERM did not produce a final runtime snapshot;
the exact final instruction count is therefore not claimed.

## Why this checkpoint does not claim an image

The complete retained runner log contains one presenter frame: resource=0,
kind=clear, cause=reset, resource_frames=0. The native NVIDIA Tegra X1 presenter
and hardware GL backend opened, but no guest-resource frame reached it. The
complete guest serial log has a dummy console and ttyS0; it contains no DRM,
virtio_gpu or fbcon initialization. No guest frame, panel image or KDE success
is claimed. Backend initialization and clearing are not guest rendering.

Historical physical S30 provides the next concrete diagnostic: its original
virtio_gpu module bound successfully, created fb0=virtio_gpudrmfb, and reached
the guest shell, while fbcon explicitly deferred takeover. That run sent its
console only to ttyS0. G01 will reuse the existing original kernel, signed
modules and separate diagnostic initramfs, enable tty0 alongside serial, and
use the standard fbcon=nodefer option. Kernel documentation describes this
option as binding fbcon immediately when deferred takeover is compiled in:
https://docs.kernel.org/fb/fbcon.html . This is a testable diagnosis, not a claim
that the forthcoming physical image has already succeeded.

The fixture combines original Ubuntu kernel/modules and original Alpine
userspace with a separate diagnostic /init. It is not full Ubuntu desktop
acceptance. No guest kernel, libc, Mesa, systemd or application source is
patched for this pivot. G01 was not launched by this checkpoint.

## Preservation and evidence scope

The full closed sample and COW were exported on the Switch and independently
verified after transfer both on the laptop and in the working environment:

- Archive: 700,814 bytes, SHA256 701d6f3956e24da4f293846a84de9fba7121cc08c6f676a9c3c9f5419f7f49f8.
- 64 regular files; gzip CRC, exact inventory, source identities and all member
  hashes passed. Extracted files were fsynced and read back.
- COW: 134,164,480 bytes, SHA256 4135eac2e9507f8182d97c1de485bbb38e4a081755f21d794e58de2e6a47b8f7.
- The COW mount and original sample remain on the device. No cleanup or restart
  occurred in this checkpoint. The original kernel, initrd, base, runtime and
  ARM64 loader retain their five final input seals.

Private full archive/COW contents are retained outside Git. This directory
contains the exact serial log, exact selected presenter lines, the final
sampled progress lines, the stop/closure evidence and verification metadata.
The full runner log seal is in outcome.json. SHA256SUMS covers this publication.
A slot, common IPL and SD were not changed.
