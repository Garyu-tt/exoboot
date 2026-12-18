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
