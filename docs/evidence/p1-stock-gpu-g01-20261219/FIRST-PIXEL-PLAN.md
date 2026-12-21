# G01: guest Linux console pixels

## Frozen attempt

The reviewed launcher `launch_stock_gpu_g01.sh` is 19621 bytes, SHA256 `83c808b93a75a8ebe2cdd9ae1ce86b764c16a6ff9da4aad9774adbc13bd9f5cb`. It is unchanged after root accepted the independent review and began physical staging. This directory's author performed only local preparation and pure offline checks; root owns every physical action.

G01 uses the qualified native09 runtime and the existing S30 original Ubuntu kernel/module diagnostic fixture. Its userspace is the existing original Alpine minirootfs, not the full Ubuntu desktop. No disk, new COW, network, evdev endpoint, new CPU build or guest/kernel patch is required.

| Input | Existing target path | Bytes | SHA256 |
|---|---|---:|---|
| native09 | `/run/p0/p1-stock-amd64v1-s35-01/runtime/bin/linux_direct16` | 602544 | `fb8a4596ec982a44f02a414ac8a626ac1b82ce351cbeb80284e4d49d4681306b` |
| Original kernel | `/run/p0/p1-a6a743/s30/vmlinuz-6.8.0-151-generic` | 15128968 | `fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be` |
| Existing S30 initramfs | `/run/p0/p1-a6a743/s30/initramfs-p1-stock-gpu-6.8.0-151.cpio.gz` | 3896968 | `59db46916350196baffae6510a08729935d31a92ac48a980bfb4c41894df7550` |

`existing-artifact-verification.json` records local gzip/CPIO verification and all 532 entries' exact bytes/modes/owners/timestamps/device numbers. The two unchanged signed x86-64 modules were checked as ELF64/ET_REL/EM_X86_64, without execution. Original `/init` explicitly loads `virtio_dma_buf` then `virtio_gpu`, checks binding, prints `P1GPU-DRIVER-PASS`/`P1GPU-END`, and opens the existing interactive serial shell.

## Why the console route is concrete

Actual closed physical S30 serial already has `Initialized virtio_gpu ... virtio-mmio.0`, `fbcon: Deferring console take-over`, `fb0: virtio_gpudrmfb frame buffer device`, driver PASS and `skrillex-stock-gpu#`. Its only presenter frame was resource zero. The kernel has deferred fbcon enabled and no boot-logo support. S30 selected only the serial console.

G01 uses:

```text
console=tty0 console=ttyS0,115200 earlyprintk=serial,ttyS0,115200 nokaslr maxcpus=1 rdinit=/init nolapic noapic acpi=off hpet=disable fbcon=nodefer
```

The serial console stays last, preserving `/dev/console` for the existing init/shell. The virtual terminal becomes an additional kernel console, with immediate fbcon binding. Standard semantics: [fbcon](https://docs.kernel.org/fb/fbcon.html), [multiple kernel consoles](https://docs.kernel.org/admin-guide/serial-console.html).

Frozen native09's zero-page builder zeroes boot parameters and copies the setup header from offset0x1f1. It supplies no screen_info/EFI framebuffer address or geometry. simplefb/efifb/VESA cannot provide an earlier framebuffer from a command-line name alone. Stock VirtIO-MMIO GPU device16 at0xf0003000/IRQ9 is independent of PCI. Its original module alias is `virtio:d00000010v*`. [Boot-parameter layout](https://docs.kernel.org/arch/x86/zero-page.html).

S35's actual final serial has no GPU/DRM/fbcon initialization. An older Ubuntu initramfs inventory lacks the GPU modules, but is not the exact final expanded initramfs. The established S35 finding is **no observed GPU driver load**; exact final archive inclusion is a separate targeted check.

## Closure, memory and capture

Root observed S35 close with raw143 at `2026-12-19T16:04:13Z` and preserved its complete archive/COW off-device. The launcher checks current exact closure, all four owner records absent, no existing guest process, source/runtime/manifest/old launcher/five final seals, the original private COW mount, target archive and the hash-bound real preservation receipt. S35 COW, runtime and evidence stay in place.

The new sample is `/run/p0/p1-stock-gpu-g01-01/sample-g01`. Atomic sample/supervisor-once directories prevent replay; the detached supervisor repeats guards and fresh admission. Root stages the launcher and exact `s35-preservation.json` (11800 bytes, SHA256 `cafd381af17645208a441e55c3a54db846bb988d1c6c49420f2d5797d279c16a`) in its private parent directory. Root's preflight and one launch take exact arguments `143 2026-12-19T16:04:13Z`.

Profile16 remains1536MiB, as in both stock-GPU controls. Frozen profile16 accepts only1536/3072; switching to ordinary512 would also change layout/clock/canonical-pair behavior. Root approved retaining1536. The fresh memory floor is1968MiB above free CMA, zero swap: guest1536 + backend8 + max(startup280, steady24+GPU256) + host128 + capture8 + records8. No cache/guest/COW/file residency credit is taken. The saved S35 end snapshot has156127232 bytes beyond this floor, but actual admission uses fresh target values. Observe log/allocation growth: the records allowance is accounting, not a file-size limit.

Bounds remain8 billion retired instructions,1.1 million calls,7200 host seconds, TERM grace5s. Capture is mandatory at fresh `sample-g01/capture-01` but no signal is sent automatically. The script also sends no guest input. Host/GPU resources are retained.

## Commands only after the new prompt

External prerequisites: root confirms this **G01** runner's live PID/starttime/boot, actual `P1GPU-END` and `skrillex-stock-gpu#`, and empty pending serial input. Never use the historical S30 prompt or timed input.

Read these small fields first:

```sh
/bin/busybox id -u
/bin/busybox uname -m
/bin/busybox uname -r
/bin/busybox cat /sys/class/graphics/fb0/name
/bin/busybox cat /sys/class/graphics/fb0/virtual_size
/bin/busybox cat /sys/class/graphics/fb0/bits_per_pixel
/bin/busybox cat /sys/class/tty/tty0/active
/bin/busybox ls -l /dev/fb0 /dev/tty0 /dev/tty1 /dev/dri
```

Expected identity is root/x86_64/6.8.0-151-generic and fb0 name `virtio_gpudrmfb`. Record actual geometry/VT instead of assuming them.

`guest-tty1-marker.sh` is a prepared, unexecuted body for `/bin/busybox sh -s -- NONCE A` at that confirmed prompt. Send the file text in a quoted here-document through the existing serial input; it need not create a guest file. Supply one fresh32-character lowercase hex nonce and preserve the injected bytes. It validates guest identity, original init/BusyBox/module hashes, unique GPU binding, fb0 and tty nodes; runs stock `chvt 1`; confirms actual active VT1; then writes a green nonce/banner to **guest `/dev/tty1`**. PhaseB writes a blue banner with the same nonce. Both are finite console writes and report `frame_claimed=false`.

The operative step after those guards is ordinary guest console output:

```sh
/bin/busybox chvt 1
printf '\033[0m\033[42m\033[2J\033[H\033[97mG01 ORIGINAL X86 LINUX GUEST\nnonce %s\nphase A\n\033[0m' "$nonce" > /dev/tty1
```

Linux fbcon executing in the x86 guest turns those characters into pixels. No host test image or host framebuffer mapping is used. The marker has no installation, service, remount, DISPLAY/Wayland/DBus guess, renderer override or persistent guest file write.

## Acceptance

Require guest identity/DRM/fbcon and exact nonce/phase receipt, then raw presenter lines with a **nonzero resource**, advancing resource frames and matching producer/consumer presentation. Retain raw `gpu-virgl` command/rejection/backend/fence/copy counters. A resource-zero clear/reset or presenter-open message is insufficient.

Root can request the configured one-shot capture after independently checking exact live owner and `capture=configured`. Preserve original PPM/JSON, hashes and frame/resource identity. A request may consume a subsequent cursor/console frame; inspect the actual nonce/phase in the image instead of assuming it. The launcher itself sends no signal.

A real Switch-panel photo/direct physical observation must corroborate the visible guest content. Captured pipeline pixels alone do not establish physical-panel output. Two marker phases can strengthen correspondence without assuming two captures. Do not infer KDE or guest3D acceleration from a fbcon frame or Tegra host renderer.

If the panel remains black, distinguish absent guest fb0, deferred/taken-over fbcon, absent nonzero resource traffic, rejected transfer/import, and native presentation before choosing a change. Preserve evidence at each boundary. The separately assigned original-package graphical-session plan follows this console diagnostic; sealed G01 is not modified for it.
