# Stock Ubuntu boot route for a future Plasma test

## Result and provenance

S35's early boot could register the MMIO GPU but **could not load its guest
driver from the supplied initramfs**. The kernel has built-in VirtIO-MMIO,
block, net and DRM core support. Its VirtIO GPU and input drivers are modules.
Neither driver nor the GPU's DMA-BUF dependency is in the actual S35 CPIO.
This explains the missing early GPU. The later root-filesystem coldplug path
is present. Its success or failure remains unobserved.

The read-only 3 GiB ext4 hashes to
`32cf6249beec88a14072c836c8da97bfd145e6f7ecbd71a21310e3988010b202`.
The original kernel in /boot matches the archived S35 seal. The initramfs
needs a byte-level comparison because S35 passed an expanded file.

| Representation | Bytes | SHA-256 |
|---|---:|---|
| /boot/initrd.img-6.8.0-151-generic | 19,657,493 | `6877e6f862d7812c061b192add26ac849f6bd8ed00d15eececda9ba590d35863` |
| Original 11,561,984-byte prefix plus decompressed 8,095,509-byte gzip tail | 38,792,704 | `fa8616079b7f71ac7bbe011c8a169395a29a215497d177f749bb4de404a05874` |

The second digest matches S34 `original-init-binding.json` and S35
`final-inputs.sha256`. The latter associates that digest with the exact
`/run/p0/p1-stock-amd64v1-s32-01/initrd.img` argument recorded in native09
`checkpoint.json`. A separate read of the private, retained S35 `argv.nul`
confirmed all 31 arguments. The file is 994 bytes, SHA-256
`dad9eb0a24ff23821751570bf0c808560ff20364620b21c7cf7eea54bffcdc3b`.
Removing its trailing NUL and replacing the remaining separators with spaces
gave exactly `actual_runner_cmdline_display`. The public audit checks this
pinned display and the final seals without requiring the private file.
Both CPIO archives are parsed in memory, including 528
headers with trailers. The sole /init has the recorded offsets and hash.
The installed `COMPRESS=zstd` setting cannot be used to guess the on-disk
container format.

## Why MODULES=most did not bring in the GPU

The installed `/usr/share/initramfs-tools/hook-functions` default group list
at line 653 omits `minimal_drm`. Lines 814–816 include `virtio-gpu` for that
group. The separate `hooks/framebuffer` declares `OPTION=FRAMEBUFFER` at line
4 and would select `fbdev minimal_drm` for this policy at line 27.
`mkinitramfs` line 445 calls the optional hook path, whose test in
`hook-functions` lines 989–993 skips an unset, empty or disabled option.
The stock configuration sets `MODULES=most` and leaves FRAMEBUFFER unset.
The explicit modules list is empty. The resulting archive lacks
`scripts/init-top/framebuffer` and `conf/modules`. Its early udev does issue
add events, but the only VirtIO-named module among 148 is virtio-rng.

On the installed root, the following original 6.8.0-151-generic modules,
module aliases and dependencies agree with their decompressed metadata.
Each has a module signature trailer. The audit makes no trust-chain claim.

| Guest device | MMIO and IRQ | Stock module | Dependency |
|---|---|---|---|
| GPU, ID 16 | 0xf0003000, 9 | virtio-gpu.ko.zst, alias virtio:d00000010v* | virtio_dma_buf.ko.zst |
| Touch, ID 18 | 0xf0004000, 10 | virtio_input.ko.zst, alias virtio:d00000012v* | none listed |
| Gamepad, ID 18 | 0xf0005000, 11 | same input module | none listed |

The stock /etc and /usr/lib modprobe snippets examined contain no active
VirtIO exclusion. The main system's systemd-udev-trigger unit requests
all-device add events when /sys is writable. Rule 80-drivers uses MODALIAS
for kmod loading. Rule 71-seat marks DRM cards as seat masters, and
70-uaccess tags card and render nodes. A DRM core load requested by logind
alone does not select virtio_gpu.

## What actually ran

- S33 reported status 3 without proof that /init ran. S34 mounted vda
  read-only, reached systemd's autofs4 message and stopped with status 3.
- S35 registered the MMIO GPU range, mounted the same UUID read-only,
  completed initramfs and reached the systemd 255.4 transient machine-ID
  message. Its owner ended the run with status 143. The last sample was
  4,561,628,552 retired instructions. A single presenter clear and zero
  guest resource frames were recorded. No subsequent udev-trigger, VT,
  SDDM, logind or Plasma success is established.
- S34 and S35 used only `console=ttyS0,115200` with a dummy console. The
  kernel supports VT, VT console binding, DRM fbdev emulation and deferred
  fbcon takeover. The static stock getty@tty1 dependency checks /dev/tty0.
  SDDM conflicts with that getty and orders itself after it. Both SDDM and
  logind refer to /dev/tty0. These facts do not identify an active guest VT.
  Serial-only logging does not disable kernel VT support.
- The default target is graphical.target. Its display-manager alias resolves
  to SDDM, ordered after logind and udev settle. System and user D-Bus socket
  links are installed. The p1 session selects plasmawayland.desktop with
  Relogin=false. Its stock wrapper calls startplasma-wayland. The Wayland
  target requires KWin and the workspace. The core target wants plasmashell.
  The original wrapper enables Xwayland. No session startup was performed.

## Proposed isolated next run

1. Retain the verified kernel, expanded initramfs and immutable compressed
   base. Keep the existing root UUID, `ro rootwait systemd.unit=graphical.target`
   and serial diagnostic path. Use a fresh, exclusive RAM-backed disk COW
   and new evidence directory, with no reuse of prior COWs. The ordinary
   ext4 fstab entry uses defaults. Verify the root becomes writable through
   COW when the system's normal remount occurs. A permanently read-only
   diagnostic chroot cannot qualify this session.
2. The least invasive explicit loading trial is to add
   `modules_load=virtio_gpu,virtio_input` for **main systemd**. The installed
   systemd-modules-load executable contains the key `modules_load`. Its unit
   is wanted by sysinit, lists the `modules-load` command line condition
   and also checks modules-load.d directories. /etc/modules-load.d contains
   the modules.conf link. Treat actual option parsing and successful loads
   as checks for the next run. The initramfs /init is a shell script and
   does not consume that key. No command-line switch can supply missing
   module files. An optional early-text diagnostic can replace the serial
   console clause with `console=tty0 console=ttyS0,115200 fbcon=nodefer`,
   keeping serial last. It cannot bind an absent framebuffer.
3. If an actual **pre-root** framebuffer is needed, a separate future
   generated initramfs is required. On an isolated disposable writable clone,
   use the stock initramfs-tools module list for virtio_dma_buf, virtio_gpu
   and virtio_input. Keep the original /init, kernel and module binaries.
   Verify the generated archive includes each module, dependency metadata,
   and explicit load list. Seal it under a new digest and account for its
   changed size before any deployment. No such image was generated here.
4. Historical admission used 1,536 MiB guest RAM, 128 MiB COW cap including
   metadata and only 34,803,712 bytes unreserved after preserving CMA and
   reserves. Recheck live capacity independently before any later run.
   The three historical COWs share a 134,164,480-byte size and digest.
   This gives no measured writable-session headroom. Track actual allocation,
   free space and write failures. Never enlarge the cap using CMA or cache
   credit. Run only one bounded owner with an independent stop policy.
5. Require actual virtio_gpu binding, the DRM card and render node, input
   binding, active seat and VT, logind user/type, both bus owners, KWin and
   shell. Preserve a new guest resource frame and real panel observation.
   Test the client renderer separately and correlate its workload to the
   same runner's hardware backend. A console or DRM card cannot establish
   acceleration.

## Reproduction

Run here under Linux with Python 3, debugfs and zstd. The local ext4 path
must identify the original regular file. Only debugfs cat, stat and ls are
used. No mounts, guest execution, authentication files or live interfaces
are involved. The compressed base is identified through the S35 seals only.

```sh
python3 -B -m unittest -v
python3 -B audit_stock.py .. "$STOCK_EXT4"
```

The JSON includes checked line numbers in the stock files and a summary of
the retained observations. SHA-256 pins for the eleven archived inputs are
in the script. The read-only audit checks the whole image hash at the start
and filesystem identity at the end.
