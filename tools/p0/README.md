# Physical P0 diagnostics

`fbdev_read.c` captures visible pixel rows from the existing `/dev/fb0` mode.
It opens the device read-only, uses only `FBIOGET_FSCREENINFO` and
`FBIOGET_VSCREENINFO`, and requests a read-only shared mapping. It does not
write the device, set a mode, change VTs or permissions, or access `/dev/mem`.

Build with the existing Linux AArch64 cross compiler, for example:

```sh
aarch64-linux-gnu-gcc -static -std=c11 -O2 -Wall -Wextra -Werror -Wpedantic \
  tools/p0/fbdev_read.c -o /fresh/output/fbdev-read
```

Record the exact compiler, source and binary hashes alongside the actual
build receipt. Transfer the binary to a new RAM path on the existing host.
After separately checking that host's identity, invoke it with a new prefix:

```sh
/run/p0/fbdev-read /dev/fb0 /run/p0/fb-capture-fresh
```

Both output names use exclusive creation with no final symlink following.
An existing metadata path refuses before device access. Existing pixel output
refuses without overwriting it. Partial output and failed metadata are retained.

- `.json` records query results, capture stage, errno, byte counts and layout.
- `.pixels.raw` contains visible rows in memory order, without source stride
  padding or rotation. The metadata supplies channel bitfields and geometry.

Admission requires standard packed truecolor, 16/24/32 bits per pixel,
dimensions no larger than 8192, an allocation no larger than 64 MiB, an
in-bounds visible rectangle, and a framebuffer start aligned to the actual
host page size. Unsupported modes fail closed. The mode is queried again
after copying; a changed layout fails while preserving the captured bytes.

Hash both files on the host and verify exact exported bytes. Exit 0 means the
bounded memory read and metadata writes completed with a stable before/after
layout. Pixels can change during the copy. A framebuffer memory capture is
not an atomic scanout observation or proof of panel illumination. Guest output
must be tied independently to its captured serial log; host output is not
evidence of a guest shell or guest `uname` response.
