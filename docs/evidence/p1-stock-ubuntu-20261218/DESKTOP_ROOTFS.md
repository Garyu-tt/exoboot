# Original Ubuntu desktop rootfs preparation

An independent Ubuntu 24.04.5 rootfs now contains 848 installed stock packages,
including systemd, Plasma, KWin, Mesa, Konsole and Dolphin. The original signed
Ubuntu 6.8.0-151 kernel and modules are installed. The distribution's own
`update-initramfs` generated a boot initrd. No guest program, kernel, module or
initramfs hook was patched or rebuilt.

This packet qualifies native-host image preparation only. Package scripts ran
inside an isolated x86-64 chroot on the existing Linux build host. It does not
claim that Skrillex booted systemd, that KDE ran, or that hardware acceleration
worked. The existing original-kernel cold run retains its independent inputs
and scope. A subsequent disk/QEMU boot control is recorded separately.

## Distribution provenance and trust

The original Ubuntu Base archive is the same input described in
`UBUNTU_BASE.md`: 30028293 bytes, SHA-256
`e77b6f10c2590cef872b33ee9f635a0e3fd1f57fb074c0e52b5c7f56147a0c86`.
Its 3416 members were materialized with original metadata, usrmerge symlinks
and both hardlinks. The existing builder's path/parent checks prevent archive
symlinks from redirecting writes outside the fresh tree.

The original `gpgv` and Ubuntu archive keyring verified the original
`SHA256SUMS.gpg` against `SHA256SUMS` with exit zero. The logged signing key is
`843938DF228D22F7B3742BC0D94AA3F0EFE21092`, Ubuntu CD Image Automatic Signing
Key (2012). This is an additional verification performed after the original
Base download packet; the earlier packet's lack of a GPG claim remains an
accurate description of its earlier stage.

The original APT, keyring and repository configuration performed `apt-get
update` and downloaded packages with normal signature and checksum checking.
No unauthenticated, certificate-bypass or alternative-repository option was
used. The download-only cache contains 762 packages totaling 442103102 bytes.
The cache's original dpkg status and repository configuration remained
unchanged. Package filenames, sizes and SHA-256 values are in its complete
receipt; signed InRelease files and the original Base signature are included
in this packet. Full raw indices and package archives remain on the build host.

The initial host umask created the chroot root with mode 0700, causing APT's
ordinary warning that it could not use its `_apt` sandbox account. The owned
chroot root was corrected to normal mode 0755, with a separate receipt. No
repository or signature policy changed. The warning remains in the raw log.
The current preparation recipe creates mode 0755 explicitly and requires a
successful Base checksum signature verification.

## Stock installation

Installation used a separate copy of the prepared cache. A temporary standard
`policy-rc.d`, returning 101, denied package service starts during image
preparation. It was removed after each operation. No host filesystem, `/proc`,
`/sys`, or physical device was mounted into the chroot. Package post-install
scripts reported the corresponding expected environment limitations; those
raw stderr messages are preserved. No processes remained rooted in the image
when preparation was checked.

The explicit stock package selection was:

```
systemd-sysv udev dbus-user-session libnss-systemd libpam-systemd
ca-certificates curl iproute2 iputils-ping kmod
kde-plasma-desktop plasma-workspace-wayland konsole dolphin
mesa-utils libgl1-mesa-dri
linux-image-6.8.0-151-generic=6.8.0-151.151
linux-modules-6.8.0-151-generic=6.8.0-151.151
initramfs-tools
```

APT selected dependencies from the signed indices. The initial desktop/kernel
installation retained 765 package archives totaling 496405490 bytes. A later
normal installation added nine initramfs-tool dependencies. The final package
database contains 848 installed packages, including the original Base set.

| Component | Installed stock version |
| --- | --- |
| Kernel and modules | `6.8.0-151.151` |
| glibc | `2.39-0ubuntu8.8` |
| APT | `2.8.3` |
| systemd | `255.4-1ubuntu8.19` |
| Plasma desktop/workspace | `4:5.27.12-0ubuntu0.1` |
| KWin Wayland | `4:5.27.11-0ubuntu3` |
| Mesa DRI and Gallium | `25.2.8-0ubuntu0.24.04.5` |
| Konsole and Dolphin | `4:23.08.5-0ubuntu4` |
| initramfs-tools | `0.142ubuntu25.8` |

These are installed files and package metadata, not runtime renderer results.
The complete `dpkg-query` output is preserved. `dpkg --audit` returned zero
with empty output. `dpkg --verify` reported no content checksum mismatch; its
22415 missing-path lines concern documentation, manual pages and translations
excluded by the original Ubuntu Base `dpkg.cfg.d/excludes`. That original
configuration was retained byte-for-byte, SHA-256
`61159013263411a7c7a4157a6ddcd4eca3329ee698e508850070af11338098db`.
The verification output is not silently discarded or described as empty.

## Initial failures and normal recovery

The first recipe explicitly used `--no-install-recommends` and omitted
`initramfs-tools`. Ubuntu's kernel package only recommends an initramfs
implementation. APT installation and all package audits succeeded, but the
recipe correctly failed when its final check could not find a generated
initrd. Its original `FAILED` receipt is retained.

A separate continuation installed the stock `initramfs-tools` package and its
dependencies. Because the kernel was already installed, its normal trigger
did not create a first initrd; the continuation's final listing still failed.
That second receipt also remains unchanged. The final continuation ran the
ordinary explicit creation operation:

```
/usr/sbin/update-initramfs -c -k 6.8.0-151-generic
```

It succeeded, followed by the package audit, verification and an actual
`lsinitramfs` listing. The stock tool selected gzip because zstd was absent,
and reported that choice. No hook or guest program was altered to make this
work. The current general installer explicitly requests `initramfs-tools`
and creates the image if a package trigger has not done so.

| Final artifact | Bytes | SHA-256 |
| --- | ---: | --- |
| Original installed kernel | 15128968 | `fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be` |
| Stock-tools-generated initrd | 19656699 | `3d1ebb82e45ceb06731806a31c7046e56b3566e22e38b125c8eeb5caf4fad38c` |
| Installed dpkg status | See receipt | `5b5f95960902eac1f2610e394086fe4286804b24ff3fe999c2fad6fa1c06d5a2` |

The final successful receipt is
`desktop-install/ubuntu-desktop-initramfs-02/result.json`. The original kernel
hash is identical to the downloaded package's extracted kernel and the
separate original-kernel cold-test input.

## Reproduction and retained data

The native x86-64 build-host sequence uses fresh output directories:

1. `tools/p1/prepare-ubuntu-package-cache.py` materializes the pinned Base,
   verifies its checksum signature using its original keyring, and performs
   stock APT update/download-only operations.
2. `tools/p1/install-ubuntu-stock-rootfs.py` copies that cache, installs the
   selected stock packages, preserves the package and index inputs, suppresses
   service starts only during preparation, and checks the resulting files.
3. `tools/p1/complete-ubuntu-stock-initramfs.py` preserves and explains the
   first image's two recorded recovery stages. It is not required for a fresh
   install using the corrected general recipe.

The exact originally executed recipe versions are retained under
`desktop-install/executed-recipes`. Their SHA-256 values are recorded in each
receipt; they intentionally differ from the corrected future-use recipes.
Neither the old failure receipts nor the original package cache was rewritten
to present a cleaner history.

The build-host root is `/srv/mirbi/memory/projects/p1-a6a743`:

| Directory | Purpose |
| --- | --- |
| `ubuntu-package-cache-01` | Original materialized Base and signed download-only cache |
| `ubuntu-desktop-rootfs-01/rootfs` | Installed stock desktop tree, preserved as preparation baseline |
| `ubuntu-desktop-rootfs-01/packages` | Initial retained package archives |
| `ubuntu-desktop-rootfs-01/indices` | Full exact APT indices and signatures |
| `ubuntu-desktop-initramfs-01/packages` | Nine added original initramfs packages |
| `ubuntu-desktop-initramfs-02` | Final successful stock initrd creation and audits |

The archived evidence packet is `stock-desktop-install-evidence.tgz`, 667595
bytes, SHA-256
`6d140653c28741a56ad9921599ed3522d4e64273304370f8d62487548333eccb`.
It contains 60 files: exact recipes, raw installer/audit logs, complete input
manifests, original Base signature and signed InRelease files. Large package
archives and the rootfs stay in the isolated build-host directories above.

An independently requested download-only host-header package is also recorded:
`libdrm-dev_2.4.125-1ubuntu0.1~24.04.2_amd64.deb`, 314338 bytes, SHA-256
`ffc5f987e5361a1acd7337b9b4e32e3993901453e179f275ce9a338c8004f1a8`.
Its exact signed-index stanza and receipt are included. Only architecture-neutral
headers are intended for the separate native host adapter; its amd64 libraries
are not ARM64 runtime dependencies and were not installed on the host.
