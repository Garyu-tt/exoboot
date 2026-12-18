# Stock Ubuntu kernel, initrd and systemd boot control

The prepared stock Ubuntu desktop rootfs booted from a regular ext4 image under
QEMU TCG. The original Ubuntu 6.8.0-151 kernel ran its normal generated initrd,
mounted the root filesystem and started the original systemd as PID 1.
The normal serial getty opened a console; a fresh interactive nonce probe
confirmed systemd, ext4, active D-Bus/udev/networkd and installed package
versions. No failed systemd units were listed. The stock networkd obtained a
DHCP address through QEMU's standard VirtIO Ethernet device and user backend.

This is the independent software control required before running this full
rootfs through Skrillex. It does not claim a Skrillex systemd boot, a running
KDE session or hardware graphics acceleration. The separate long Skrillex
original-kernel cold run retains its own unchanged diagnostic initrd.

## Image preparation

`tools/p1/make-ubuntu-desktop-disk.py` copied the installed stock package tree
described in `DESKTOP_ROOTFS.md` into a fresh directory. It configured only
ordinary image settings:

- A hostname and root filesystem entry with a recorded ext4 UUID.
- A new machine-id initialization request.
- A systemd-networkd configuration matching the standard `virtio_net` driver,
  with IPv4 DHCP and the standard user-backend DNS endpoint `10.0.2.3`.
- A diagnostic ttyS0 getty drop-in permitting automatic local root-console
  login. The packaged getty unit and login programs remain unchanged.

This console setting is specific to the isolated test image. No SSH service or
host port forwarding was added. The native build-host resolver was replaced
in the new image; its contents were not carried into the guest. The full
configuration delta and hashes are in `desktop-disk-build/result.json`.

`mke2fs -d` populated a new regular 3 GiB file. No block device or host mount
was used. `e2fsck -f -n` returned zero. The original installed tree and dpkg
state remained unchanged, as did the earlier cold-test inputs.

| Artifact | Bytes | SHA-256 |
| --- | ---: | --- |
| Original Ubuntu kernel | 15128968 | `fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be` |
| Stock-tools-generated initrd | 19656699 | `3d1ebb82e45ceb06731806a31c7046e56b3566e22e38b125c8eeb5caf4fad38c` |
| Prepared desktop ext4 image | 3221225472 | `ec12cefe2403a6c11d6cf53ca1dfd208aa2744d9e15ef40d0de5a23dd11fb01d` |

The filesystem UUID is `8f40a6a7-43c6-40df-8fe1-000000000002`.
The baseline image is retained at
`/srv/mirbi/memory/projects/p1-a6a743/ubuntu-desktop-disk-01/ubuntu-desktop.ext4`.
It fits within a regular file; this packet makes no change to physical storage
configuration and does not qualify a transfer or a physical boot.

## Actual QEMU boot and console probe

`tools/p1/run-ubuntu-desktop-qemu.py` first checked the exact input hashes and
made a fresh disk copy for this run. QEMU used its existing TCG microvm with
1536 MiB RAM, one x86-64 CPU, standard VirtIO-blk and VirtIO-net, serial console,
and the original stock kernel/initrd. The kernel command line selected
`root=UUID=... ro rootwait systemd.unit=multi-user.target`. It did not replace
`/init`, `/sbin/init`, libc or a guest application.

The actual log shows the original initrd's udev, ext4 root mount and systemd
255.4 startup, followed by sysinit, D-Bus, networkd, logind and multi-user
targets. The initrd reported that fsck was not present in its early image;
the later stock `systemd-fsck-root` service finished successfully. The root
filesystem was then remounted read/write. The full warning and service output
are preserved rather than omitted.

Once the normal root prompt appeared, the supervisor recorded the existing
36979-byte serial prefix and its SHA-256
`1c692e0de36d7cfaaf35d256d8c0016e523276ea796f94c99774471202f121d0`.
It sent one recorded command sequence using the fresh nonce
`9f7f0c815f62c123ab7723af1e2e2d0a`. Printf format strings and separate nonce
arguments ensure echoed input cannot form the complete output markers.
The actual responses, in order, established:

| Probe | Observed response |
| --- | --- |
| `/proc/1/comm` | `systemd` |
| Kernel release | `6.8.0-151-generic` |
| Mounted root filesystem | `ext4` |
| D-Bus, udev and networkd | All `active`, aggregate exit status 0 |
| Failed units | `0 loaded units listed` |
| Ethernet | `10.0.2.15/24`, DHCP route through `10.0.2.2` |
| Package metadata query | Stock systemd/glibc/APT/Plasma/KWin/Mesa/Konsole/Dolphin, exit 0 |
| Fresh end marker | Exact nonce, then the original interactive Bash prompt |

This probe lists installed graphics packages; it does not start a compositor
or identify a renderer. The original package versions match the installation
packet. The complete input command and raw terminal bytes are included.

The run started at 2026-12-18 05:45:00 UTC. The supervisor observed completion
after 90.697179 seconds, before the 600-second bound, and terminated only its
owned QEMU process. QEMU exited zero after that explicit signal. This is not a
guest shutdown or evidence of graceful filesystem shutdown.

The run's private disk changed through normal boot activity, final SHA-256
`781fb90353f5c2c8b6925f4231d2e553af93f565851966fb4845505a528ffc35`.
The baseline image was independently hashed again and remained unchanged.
The raw serial is 39499 bytes, SHA-256
`3519d15abd1b4fa082128d98db6179ebe3650e215dbbfd0de0d43c38e599664d`.

## Reproduction and evidence

Run the two source recipes with new output directories. The disk builder needs
the installed-tree directory and its successful initramfs completion receipt.
The QEMU runner needs the prepared-disk directory and the existing QEMU runtime
directory. Both reject changed inputs and existing output paths. The original
executed recipes and complete command arrays are in the packets below.

| Archive | Bytes | SHA-256 |
| --- | ---: | --- |
| `desktop-disk-build-evidence.tgz` | 5111 | `7d7179df2acb08a89a429303b4a9881f3b4263497cadc7fdb73079bffeda2ab1` |
| `qemu-stock-systemd-evidence.tgz` | 16835 | `a7f488b54f3f91363a2387787a56c806e7e01341b64d2755ad13f99d1a53d6bb` |

Expanded byte-preserving copies are in `desktop-disk-build` and
`qemu-stock-systemd`. The build-host run directory is
`/srv/mirbi/memory/projects/p1-a6a743/ubuntu-desktop-disk-01/qemu-stock-systemd-01`.
No duplicate control run was needed after the complete observed result.
