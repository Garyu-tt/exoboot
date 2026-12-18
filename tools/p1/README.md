# P1 dynamic Linux userspace qualification

This input extends the accepted S27 test coverage, while leaving its frozen image,
static BusyBox, launcher and recovery evidence unchanged. It is not a full rootfs
distribution and does not qualify network or graphics.

`build-userspace-probe.py` builds shared musl 1.2.5 from the pinned source archive,
compiles `userspace_probe.c` as a normal dynamic x86-64 ELF, and creates a separate
RAM-only initramfs. The ELF interpreter is `/lib/ld-musl-x86_64.so.1`; its only
`DT_NEEDED` entry is `libc.so`. Both refer to the packaged musl loader/library.
The static rescue BusyBox must match S27 SHA256
`993a417caff2c309f7cb5138a992516b2c7d45bcf808e4e00995ef7ffc49d333`.

The builder requires existing pinned musl/GCC14/make/BusyBox inputs, creates a new
output directory exclusively, and installs musl only under that directory. It
records commands, tool identities, environment, logs and output hashes. It
performs no download, global package installation or device operation. Compilation
uses `-O2 -fno-tree-vectorize -fno-tree-slp-vectorize`, as did S27; this is not a
claim that the ELF contains no SIMD instructions. No CPUID capability is changed.

## What the actual probe verifies

The guest `/init` mounts proc/sysfs/devpts, starts the dynamic program, prints its
exit status, then launches the preserved static shell at `skrillex-p1#`. Mount
failures are printed separately. The program arms a 30-second Linux alarm and
checks these results in order:

| Marker | Required observed result |
|---|---|
| `P1:dynamic-enter` | Dynamic loader reached main; guest uname is x86_64. |
| `P1:file-io PASS` | Exclusive file create, exact write/read round trip, seek, stat size, close and unlink. |
| `P1:mmap-mprotect PASS` | Three anonymous pages written with a computed pattern, changed to read-only, verified and unmapped. |
| `P1:fork-exec-wait PASS` | Real child executes the same dynamic ELF, computes 526, sends it through a pipe, exits 37; parent verifies bytes and wait status. |
| `P1:pthread-tls PASS` | Two concurrent threads start with distinct TLS and errno state, cross a barrier, yield, preserve values, return computed results, and join. |
| `P1:futex-wait-wake PASS` | Explicit Linux FUTEX_WAIT_PRIVATE actually blocks; FUTEX_WAKE_PRIVATE must report exactly one awakened waiter, which returns 43. |
| `P1:SUITE PASS` | Every earlier stage passed and program exits zero. |

A successful ELF inspection, native host run, transport delivery or displayed init
banner is not guest acceptance. Require the complete ordered result and zero exit
on the selected guest engine. Native and reference-engine checks are recorded
separately from execution on the physical Switch.

The accepted S27 kernel disables SHMEM/tmpfs, block, networking, eventfd/epoll and
graphics. This probe uses the writable initramfs for file checks and does not claim
those omitted facilities. Distribution rootfs, package manager, virtual devices,
networking, display and hardware acceleration remain separate P1 gates.

## Build with the preserved VM inputs

```sh
project=/srv/mirbi/memory/projects/exoboot-skrillex-b130-20261217-cab492
sdk=/srv/mirbi/memory/projects/exoboot-visual-20261217-3eb8805d/exodus-build/host-deps
python3 tools/p1/build-userspace-probe.py \
  --output "$project/p1-userspace-new" \
  --musl-archive "$project/p0-musl-shell-95a313b70492/sources/musl-1.2.5.tar.gz" \
  --busybox "$project/p0-musl-repro-95a3/busybox-x86_64-musl" \
  --cc "$project/p0-tiny-linux-6.12.117/bin/cc" \
  --make "$project/p0-tiny-linux-6.12.117/tools/usr/bin/make" \
  --host-deps "$sdk" --jobs 2
```

The final native smoke check uses an isolated child chroot into newly written files
and the exact guest interpreter path. It requires permission to chroot and mounts
no host filesystems. It validates the test itself on x86-64 Linux, without claiming
the Skrillex run succeeded.

Run `python3 tests/test_p1_userspace_image.py` for malformed-ELF rejection and cpio
metadata/alignment checks. The C probe builds with `-Wall -Wextra -Werror`.
For a later physical run use a fresh bounded launcher, keep original S27 inputs,
verify all hashes, and preserve complete UART/runner logs and source identities.

## Official Alpine base rootfs

`make-alpine-rootfs.py` accepts the existing official
`alpine-minirootfs-3.25.1-x86_64.tar.gz` archive, SHA256
`b1382140c8e6c1b83d2aa7a1e2f1ea96d049110e9e75f79ea64af63ec0fa5a53`.
The archive is available at the Alpine release server:
<https://dl-cdn.alpinelinux.org/alpine/v3.25/releases/x86_64/alpine-minirootfs-3.25.1-x86_64.tar.gz>.
Its checksum was compared with the official `.sha256` file. No GPG signature
verification is claimed.

The builder inspects tar members without extracting them on the host. It preserves
all 520 named distribution members, including dynamic BusyBox, musl, apk, the
installed-package database and repository configuration, with their original file
contents, symlinks, permissions, owners and timestamps. It rejects duplicate or
unsafe paths and any parent that would traverse a symlink during unpacking.
The overlay only adds a static `/init`, the exact S27 BusyBox at `/p1/busybox`,
`/dev/pts` when absent and four console device nodes. An existing distribution
path cannot be replaced by the overlay. The helper basename must be `busybox`
for the accepted minimal build's applet dispatch.

```sh
python3 tools/p1/make-alpine-rootfs.py \
  --rootfs /path/alpine-minirootfs-3.25.1-x86_64.tar.gz \
  --rescue-busybox /path/busybox-x86_64-musl \
  /path/new-alpine-image
```

The new init executes the distribution's own dynamic `cat`, `uname`, `apk
--version`, and `apk --no-network info`, preserving their real output and exit statuses. It
then opens the distribution shell, retaining a static rescue shell if that shell
exits. Successful local package database queries do not establish DHCP, DNS,
HTTPS or downloads from package repositories. No network request is performed
by this image's automatic smoke checks.

## Guest device nodes and isolated block qualification

The next image revision mounts the guest's standard devtmpfs on `/dev`, then
creates `/dev/pts` before mounting devpts. This makes kernel-created virtual
device nodes visible without porting physical platform drivers. The inherited
console file descriptors remain open across the devtmpfs mount.

`make-block-fixture.py NEW_DIRECTORY` creates a fresh 16 MiB ext4 regular file,
using existing e2fsprogs, and verifies its initial contents with read-only fsck
and debugfs. It never mounts a host filesystem or opens a physical block device.
The default diagnostic UUID is `8f40a6a7-43c6-40df-8fe1-000000000001`.
Commands, tool hashes, input payload and initial image hash are recorded.
This fixture binds its actual bytes; no claim of byte identity across arbitrary
e2fsprogs builds or filesystem hash seeds is made.

Pass `--block-probe-nonce` with 32 fresh lowercase hexadecimal characters to the
Alpine packer to opt into an additional test before the APK stage. Attach only
a fresh copy of the recorded default-UUID fixture with the hosted runner's
`--disk-rw` option. The replay backend advertises the standard VirtIO MMIO block
device; the Linux guest uses its existing virtio-blk driver.

The opt-in script first mounts `/dev/vda` read-only with journal replay disabled,
checks its fixture identity and reads the initial value. It then unmounts, mounts
read/write, computes `input * 3 + 19` into a fresh nonce-named file, synchronizes,
unmounts, remounts read-only and prints the actual file and SHA256. A complete
BEGIN/INPUT/READBACK/END sequence and zero block exit must be followed by
independent host debugfs readback and a clean filesystem check after guest exit.
A missing disk fails explicitly without attempting a write. The ordinary image
runs no block probe. This optional gate does not hide an independent APK
translation failure or imply successful package downloads.

## Standard guest network qualification

`--network-probe-nonce` opts into a separate DHCP/DNS/repository probe after the
local userspace checks. The nonce is 32 fresh lowercase hexadecimal characters.
It adds only `/p1/network-test.sh` and its call from the diagnostic init; all
original distribution programs and configuration bytes are preserved in the
initial image. The default image still performs no network request.

The probe uses the original `ip`, `udhcpc`, its unchanged distribution hook,
`nslookup`, and APK. The ordinary DHCP hook configures the address, routes and
resolver. `apk update` retains the stock HTTPS certificate and signed repository
checks, then `apk fetch` downloads the ordinary `ca-certificates` package from
the unchanged repository configuration into guest RAM. It does not install a
package or disable trust checks. The serial log records the selected UTC, MAC,
lease/address/routes, DNS reply, repository output, package hash and separate
DHCP/DNS/HTTPS/PACKAGE/END markers. The independent network exit must be zero;
the local userspace PASS alone is insufficient.

For Skrillex use its optional native host libslirp adapter (`--net-user`) and
explicit recorded host UTC (`--rtc-host`), with an already working native host
uplink. The standard guest VirtIO-net driver remains unchanged. First use an
ordinary QEMU VirtIO-net control to check the guest probe, then an exact-source
Skrillex run. This diagnostic Alpine/custom-kernel gate does not replace the
main stock Ubuntu kernel and stock userspace acceptance requirement.

## Original matching Ubuntu Base

`make-ubuntu-rootfs.py` packages official Ubuntu Base 24.04.5 amd64, source SHA256
`e77b6f10c2590cef872b33ee9f635a0e3fd1f57fb074c0e52b5c7f56147a0c86`.
It preserves all 3416 original members, including usrmerge symlinks and the two
hardlink groups for Perl and gunzip. Hardlinks share an actual newc inode and
link count; their content is stored once. The builder rejects cyclic/missing
hardlink targets, symlink parents and unsupported extended attributes rather
than silently dropping their semantics. It never extracts supplied paths on
the host or replaces an original distribution file.

```sh
python3 tools/p1/make-ubuntu-rootfs.py \
  --rootfs /path/ubuntu-base-24.04.5-base-amd64.tar.gz \
  --rescue-busybox /path/busybox-x86_64-musl \
  /path/new-ubuntu-image
```

The separate diagnostic init runs the original `cat`, `uname`, `getconf`, APT,
dpkg-query and interactive Bash. It is intended for an original distribution
kernel; it does not install systemd, KDE or custom guest libraries. Ubuntu Base
does not contain those desktop/init packages initially. Add them through the
ordinary signed distribution repositories in a separate package preparation
step. `tests/test_p1_ubuntu_rootfs.py` checks the hardlink wire representation,
usrmerge preservation and malformed archive rejection.
