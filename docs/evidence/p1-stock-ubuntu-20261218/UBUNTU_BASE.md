# Original Ubuntu Base and matching stock-kernel software control

The original Ubuntu 6.8.0-151-generic kernel boots the matching, unmodified
Ubuntu Base 24.04.5 userspace in ordinary QEMU. The control reached original
glibc 2.39, APT 2.8.3, the package database and the original interactive Bash
prompt. This is a QEMU input/control result; the independent Skrillex stock
kernel cold run is still a separate gate.

The new RAM image preserves all 3416 named distribution members. Its additional
`/init` and `/p1/busybox` are diagnostic launch/rescue files. No original libc,
executable, init system or package source was changed. The original source has
usrmerge symlinks and two hardlink groups, which the packer preserves as shared
newc inodes. All four archive/serialization tests passed locally.

Ubuntu Base initially has no systemd or KDE. The image is therefore not a
complete P1 desktop or standard systemd boot. Normal official package
installation remains necessary for that final guest environment.

## Exact inputs and artifacts

| Input | Bytes | SHA-256 |
| --- | ---: | --- |
| Official `ubuntu-base-24.04.5-base-amd64.tar.gz` | 30028293 | `e77b6f10c2590cef872b33ee9f635a0e3fd1f57fb074c0e52b5c7f56147a0c86` |
| Original `vmlinuz-6.8.0-151-generic` | 15128968 | `fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be` |
| New diagnostic initramfs | 29819046 | `75cc323c39add7aa499b00fcb58dcbb0beb2b8169385b6d3a1da393654a2cac3` |
| Uncompressed newc | 78886912 | `0ba57117d2f492b5700f1d744332b46711b8b0853105f3ceb46c64c732531caf` |
| Original QEMU executable | — | `d3c1a558ad220e77a4412048c8d96b44f8c2b41c7ad2a4ecfe522a4b122fe067` |

The official download is
<https://cdimage.ubuntu.com/ubuntu-base/releases/24.04/release/ubuntu-base-24.04.5-base-amd64.tar.gz>.
Its SHA-256 matches the official `SHA256SUMS` retrieved over HTTPS.
`SHA256SUMS.gpg` is preserved, but this initial input packet does not claim GPG
verification. The download receipt records final URLs, response headers, sizes
and hashes. Original package status and repository configuration are retained.

The kernel and module source/configuration packet is described in the existing
README. No kernel configuration, source or module was rebuilt for this control.

## QEMU result

The ordinary TCG control started at 2026-12-18 05:12:24 UTC. It reached all
ordered markers and the original Bash prompt after 13.071168 seconds. The
supervisor then stopped its own QEMU process; return code zero does not mean
that the guest shut itself down. The raw runner log records the SIGTERM.

The original commands printed:

```text
Ubuntu 24.04.5 LTS
x86_64
glibc 2.39
apt 2.8.3 (amd64)
apt                  2.8.3
libc6:amd64          2.39-0ubuntu8.8
ubuntu-keyring       2023.11.28.1
P1:UBUNTU local-userspace PASS
skrillex-ubuntu#
```

Serial: 19268 bytes, SHA-256
`dcc89b053452736c0a2e8690a6fbf9fb709752b216408ad7aae0daeed8dab6dc`.
No input commands or network requests were sent in this control. It does not
qualify Skrillex translation, physical execution, systemd, rendering or KDE.

## Reproduction

Use the pinned official rootfs and accepted S27 rescue binary with
`tools/p1/make-ubuntu-rootfs.py`. The exact recipe and full manifest are in
`ubuntu-base`; the image recipe hash is
`a5108b482603853b1839c180302d31608f26a6abbaca9be6cea5d7cd5058c357`.
The fresh QEMU launcher, started/result receipts and complete logs are included.

The full source archive remains in
`/srv/mirbi/memory/projects/p1-a6a743/ubuntu-base-input-01`; the actual image is
`/srv/mirbi/memory/projects/p1-a6a743/ubuntu-rootfs-01/initramfs-p1-ubuntu-24.04.5-amd64.cpio.gz`.
The separately archived metadata/control packet is
`original-ubuntu-base-evidence.tgz`, 185710 bytes, SHA-256
`3678360f3d697a5ce1137a500b93efe15f4c69f3e134d9b8d2ecfe7be10d4a39`.
