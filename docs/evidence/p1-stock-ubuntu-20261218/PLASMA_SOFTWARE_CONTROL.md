# Stock Ubuntu Plasma session control

This continues the original Ubuntu installation documented in
`DESKTOP_ROOTFS.md`. It uses the original distribution kernel, libc, systemd,
KWin, Plasma, Mesa, Konsole and Dolphin. No guest program or kernel source is
patched. The separate QEMU control uses standard virtual devices and software
rendering; it cannot establish Skrillex execution or physical acceleration.

## Separate session preparation

`tools/p1/prepare-ubuntu-stock-session.py` copies the completed installed tree
before changing ordinary image configuration. The authenticated Ubuntu APT
indexes and keys from the earlier installation select 34 additional original
packages (5,044,626 archive bytes) for `sddm`, `xserver-xorg-core` and
`xserver-xorg-input-libinput`, including their dependencies. Download and
installation receipts retain the original index identities and each archive's
SHA-256. A temporary `policy-rc.d` denies host service starts during preparation;
the recipe removes it afterwards. No host filesystems are mounted into the
chroot, and no process remains rooted in it.

A normal local user `p1` (UID 1000, groups video/render/input) and an SDDM
autologin configuration select the original `plasmawayland.desktop` session.
The original SDDM service is enabled and `graphical.target` is selected through
the stock systemctl tool. This is a private software-control login; no SSH
service or external port forwarding is added. No renderer override variables
are placed in the guest session.

All nine installation steps finish with exit zero. `dpkg --audit` is empty.
`dpkg --verify` reports 22,516 missing paths under the original image's package
exclusion policy: 16,800 locale paths, 3,244 documentation paths and 2,472 man
pages. There are no other missing paths or content-mismatch lines; its complete
output is retained.
The prior installed source tree's package state remains unchanged. Original
package hooks regenerate the initramfs normally; no initramfs hook is patched.

| Prepared artifact | Bytes | SHA-256 |
| --- | ---: | --- |
| Original Ubuntu kernel | 15,128,968 | `fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be` |
| Stock tools' generated initramfs | 19,657,493 | `6877e6f862d7812c061b192add26ac849f6bd8ed00d15eececda9ba590d35863` |
| Separate prepared ext4 disk | 3,221,225,472 | `32cf6249beec88a14072c836c8da97bfd145e6f7ecbd71a21310e3988010b202` |
| Installed dpkg status | recorded in receipt | `132a585766cecc7da6ed0590fcd8bc28208d9145dcbe9f63d381103451e695b2` |
| Complete preparation evidence archive | 120,592 | `fdbec433a56cddfee822cf3810bd977120b8772d61856dc08c665417b05168d8` |

The disk is a new regular file, made with the existing ext4 recipe and checked
by `e2fsck -f -n` with exit zero. It has no relationship to a physical SD slot.
The previous multi-user disk and all translator cold-boot inputs are preserved.
The original packages remain available under
`/srv/mirbi/memory/projects/p1-a6a743/ubuntu-desktop-session-01`; the prepared
disk is under `ubuntu-desktop-session-disk-01` in the same project.

## Actual control procedure

`tools/p1/run-ubuntu-plasma-qemu.py` verifies the prepared input hashes and makes
a fresh run-disk copy before booting. It uses the existing QEMU 10.0.13 runtime,
the original Ubuntu kernel/initrd, a standard 2D VirtIO GPU, virtual keyboard,
block and network devices. TCG remains the default CPU engine; the completed
third control explicitly reuses available host KVM. Neither CPU engine provides
graphics acceleration in this fixture. Original guest drivers bind through
normal device discovery. QEMU's display is captured through QMP without a host
desktop window. The virtual display is 1280 by 720; this does not assert the
physical Switch panel's mode or orientation.

After the existing serial getty opens, a fresh nonce distinguishes executed
commands from terminal echo. The probe waits for UID-1000 KWin/Plasma and asks
the actual KWin instance for `supportInformation`. It starts the original
Dolphin through the existing graphical user systemd environment. QMP supplies
Ctrl+Alt+T, the shortcut declared by the original Konsole desktop file, so KWin
performs ordinary user activation and focus. A second sequence of real virtual
keyboard events types a fresh `touch /tmp/p1-keyboard-<nonce>` command. The
serial probe only inspects that file; it never creates it. QMP requests/replies,
three screenshots, user/service journals, processes, modules, input devices and
memory state are retained. The supervisor has a finite wall bound and stops
only its owned QEMU after completion.

## Completed controls and actual result

All three runs use fresh copies of the same prepared stock disk and the same
kernel and initramfs. Earlier failed controls are retained rather than replaced.

| Run | CPU / controller revision | Actual result |
| --- | --- | --- |
| `qemu-stock-plasma-01` | TCG / r1 | KWin/Plasma Wayland and support query succeed, but applications exit 134 with an incomplete serial-shell graphical environment. Captures are black; input fails. The fifth virtual endpoint also conflicts with the RTC's IRQ8. |
| `qemu-stock-plasma-02` | KVM / r2 | Normal user systemd environment launches visible original Konsole and Dolphin; wallpaper/panel appear. Keyboard nonce fails. Focus was not established by the controller; this is a localization inference, not proof of an input-driver defect. The fifth endpoint is removed. |
| `qemu-stock-plasma-03` | KVM / r3 | Stock Wayland session, both visible applications and actual graphical keyboard delivery pass. The original Konsole shortcut supplies activation; the exact typed command and next prompt appear in the capture. |

Control03 starts at `2026-12-18T06:49:01.851430Z` and ends at
`06:50:55.525270Z`; its recorded QEMU execution/control interval is
82.674371 seconds. The record's start timestamp precedes final input hashing,
so these timestamp and monotonic intervals intentionally differ. Completion
triggers an owned QEMU SIGTERM and QEMU exits zero; this is not a guest shutdown
test. The source disk hash remains unchanged.

The fresh nonce is `3bc132a46768e489175f8c2e5893b22b`. All nine ordered result
markers occur as complete lines after the recorded 40,638-byte serial prefix;
the nonce is absent from that prefix. `/tmp/p1-keyboard-<nonce>` is owned by
UID/GID 1000. `/proc/bus/input/devices` identifies `QEMU Virtio Keyboard` and
its `kbd event0` handlers. Independent offline review verifies every archived
artifact hash, the prefix, exact marker lines, the acknowledged QMP shortcut
and each typed character. The PNG visibly contains the same complete command,
the next `p1` prompt, Konsole, Dolphin and the Plasma panel/wallpaper.

The actual KWin support report identifies **Mesa llvmpipe (LLVM 20.1.2,
256 bits)**, OpenGL 4.5 Core, Mesa 25.2.8 and the DRM backend. This is software
rendering. The guest `free -m` snapshot reports 1,968 MiB total, 722 MiB used
and 1,246 MiB available; it is one snapshot, not a memory/performance benchmark.
This establishes a reproducible stock userspace, session and input software
control. It does not establish Skrillex desktop execution, physical input or
display, GPU acceleration, FPS, power use or sustained stability.

The complete journals retain warnings for missing optional
`Qt.labs.platform`/volume widget components, transient PolicyKit startup
timeouts and EGL fallback messages. PolicyKit later registers its listener in
this same run. These observations prevent a claim that every optional desktop
component is fully qualified. Their eventual resolution must use ordinary
stock packages/configuration, not guest source changes.

## Preserved evidence

| Archive | Bytes | SHA-256 |
| --- | ---: | --- |
| `qemu-stock-plasma-01-evidence.tgz` | 30,779 | `de1df57796d2bd5566d56fb2ac01aa82cc706d71661af1b18ec7528954a4ac37` |
| `qemu-stock-plasma-02-evidence.tgz` | 338,855 | `b536c7dfd9413bca4e20fbc6b50d2addf7771779557947320a5d0dc7d626e51b` |
| `qemu-stock-plasma-03-evidence.tgz` | 603,567 | `d0cb2665f02172ec2faa1a32903fc9a2df2fd16edcf0fefac7d4ba5516138211` |

Extracted directories `qemu-plasma-control-01`, `-02` and `-03` retain the exact
controller revision beside each run's raw logs, inputs, receipts and PNGs. The
third directory also contains `independent-review.json`. Large mutable run
disks remain in the VM under `/srv/mirbi/memory/projects/p1-a6a743`; their final
hashes are recorded. No process or device node is included in these archives.

The final controller SHA-256 is
`70a4213f6f5e9fcfb52812e98aa4aac50cb48113d345ed1731fa18ad231645d9`.
Its actual QEMU run is the functional validation; no identical rerun is needed.
