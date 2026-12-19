# S33: existing guest console, graphics and capture paths

This is read-only preparation from retained evidence. No VM/image scan, guest
execution, hardware action, package/configuration change or capture implementation
was performed. Commands below are for the owner after a real S33 session exists;
none has been sent to the physical guest by this lane.

## Confirmed original image configuration

The audit concerns the immutable 3 GiB rootfs SHA256
`32cf6249beec88a14072c836c8da97bfd145e6f7ecbd71a21310e3988010b202`.
The retained Skrillex packet is
`docs/evidence/p1-stock-graphics-readiness-20261218`; its original VM directory
is `/srv/mirbi/memory/projects/p1-proshka-20261218/stock-graphics-audit-01`.
Only its saved reports/package metadata were needed here.

`default.target` is graphical; the display-manager service and
`/etc/X11/default-display-manager` select SDDM. Its sole local configuration is
`/etc/sddm.conf.d/10-p1-software-control.conf`:

```ini
[Autologin]
User=p1
Session=plasmawayland.desktop
Relogin=false
```

The selected session uses the installed standard wrapper and
`/usr/bin/startplasma-wayland`. User `p1` is UID/GID 1000, with `/home/p1`,
`/bin/bash` and video/render/input group membership. The systemd user chain starts
`kwin_wayland_wrapper --xwayland` and `plasmashell`. The file name above does not
force software rendering. The audit found no renderer override in its inspected
session configuration.

Serial access is already configured: the disk-build receipt retains the exact
drop-in `etc/systemd/system/serial-getty@ttyS0.service.d/10-p1-console.conf`:

```ini
[Service]
ExecStart=
ExecStart=-/sbin/agetty --autologin root --noclear --keep-baud 115200,57600,38400,9600 - $TERM
```

Its content SHA256 is
`b2876d6547252db3bf6ff8a35eee8b32c316bed3380ec8817d0da5b7d2476518`.
The preserved QEMU control03 of this exact image contains
`skrillex-ubuntu login: root (automatic login)` and a root shell. That proves
the existing configuration works in the hosted control, not that S33 has yet
reached it. No password, shadow file or authentication token was read.

## Screenshot path: concrete limitation

The exact retained dpkg status contains `qdbus-qt5` 5.15.13-1, KWin
4:5.27.11-0ubuntu3 and Plasma workspace 4:5.27.12-0ubuntu0.1. It contains no
installed `kde-spectacle`, `spectacle`, `xdg-desktop-portal` or
`xdg-desktop-portal-kde` package. The package observation does not independently
prove that no untracked executable exists. One later `command -v spectacle`
can settle executable availability without changing the image.

The existing successful KWin command is the diagnostic `supportInformation`
request through `/usr/lib/qt5/bin/qdbus`. It is not a screenshot.
Corresponding upstream KWin 5.27.11 exposes two screenshot interfaces, confirmed
in its [legacy source](https://github.com/KDE/kwin/blob/v5.27.11/src/effects/screenshot/screenshotdbusinterface1.cpp)
and [ScreenShot2 source](https://github.com/KDE/kwin/blob/v5.27.11/src/effects/screenshot/screenshotdbusinterface2.cpp):

| Interface | Contract and limitation |
|---|---|
| `org.kde.kwin.Screenshot`, object `/Screenshot` | Legacy `screenshotFullscreen(bool)` can return a temporary image path, but first calls `checkCall()`, which checks caller authorization. |
| `org.kde.KWin.ScreenShot2`, service of the same name, object `/org/kde/KWin/ScreenShot2` | `CaptureScreen` requires a Unix file descriptor and caller authorization; a pathname argument is not its output contract. |

Both implementations look up restricted interfaces for the calling process.
A generic qdbus invocation has not been demonstrated to be an authorized capture
client in this image. The exact upstream source references and Git blob IDs are
recorded in `graphics-preparation-inputs.json`; the Ubuntu screenshot plugin was
not newly extracted or executed. Do not promise a working PNG command from these
interfaces alone. No permission override, synthetic desktop entry, custom client
or portal installation is proposed in this task.

Thus the unchanged image has **no verified ready-to-use guest screenshot route**
in the retained evidence. This is a capture-tool limitation, not evidence that
KDE cannot render. Preserve real panel observation through an existing capture
method if the owner has one. Historical QEMU PNGs cannot serve as new Switch
desktop evidence. Guest compositor metadata and resource-frame counters are
useful corroboration but do not by themselves prove visible physical output.

## Bounded future serial checks

Wait for the actual root getty before sending commands. Record a fresh marker
and the serial-log prefix position, so terminal echo or an older run cannot be
mistaken for a response. These commands create only diagnostic artifacts in
guest `/run`; they do not change packages or configuration. Guest timeouts are
not a replacement for the owner's host-side observation deadline.

```sh
S33_PROOF=/run/p1-s33-proof
umask 077
mkdir -m 700 "$S33_PROOF"
id -u
cat /proc/1/comm
timeout 10s systemctl is-active sddm
timeout 10s systemctl show serial-getty@ttyS0.service -p ActiveState -p SubState
timeout 10s loginctl list-sessions --no-pager
pgrep -u 1000 -x kwin_wayland
pgrep -u 1000 -x plasmashell
test -S /run/user/1000/bus; printf 'p1_bus_status=%s\n' "$?"
ls -l /dev/dri > "$S33_PROOF/drm-nodes.txt" 2>&1
head -c 16384 /proc/bus/input/devices > "$S33_PROOF/input-devices.txt"

as_p1() {
    timeout 20s /usr/sbin/runuser -u p1 -- env \
        XDG_RUNTIME_DIR=/run/user/1000 \
        DBUS_SESSION_BUS_ADDRESS=unix:path=/run/user/1000/bus "$@"
}
as_p1 systemctl --user is-active plasma-workspace-wayland.target
as_p1 /usr/lib/qt5/bin/qdbus org.kde.KWin /KWin supportInformation \
    > "$S33_PROOF/kwin-support.txt" 2>&1
printf 'kwin_support_status=%s\n' "$?"
wc -c "$S33_PROOF/kwin-support.txt"
sha256sum "$S33_PROOF/kwin-support.txt"
command -v spectacle
```

For a selected session ID from `loginctl list-sessions`, use only the necessary
fields: `loginctl show-session ID -p User -p Type -p State -p Active -p Leader`.
No complete process environment, account credential file or unrelated log is
needed. If startup failed, bound the next read to
`journalctl -b -u sddm --no-pager -n 50` and the selected user's corresponding
50-line journal. Avoid starting another compositor or repeating startup loops.

The previous stock QEMU control established that launching GUI applications
straight from a sparsely populated serial-shell environment can fail. If a real
application is useful as a touch target, use the existing graphical user service
environment, for example once:

```sh
as_p1 systemd-run --user --collect --unit=p1-s33-dolphin \
    /usr/bin/dolphin --new-window /home/p1
```

This opens the actual distribution application; it is not input proof by itself.
The input proof should be an actual touchscreen action on the displayed panel
or application, with a corresponding visible change. Host event3/event6 numbers
must not be copied blindly into the guest: select the real guest touch event
node from `input-devices.txt`. A bounded, non-grabbing read can corroborate that
action without inventing events (replace `eventN` before use):

```sh
S33_TOUCH=/dev/input/eventN
test -c "$S33_TOUCH" && timeout 10s od -An -tx1 -v -N 768 "$S33_TOUCH" \
    > "$S33_PROOF/touch-events.hex"
```

The standard guest event records are 24 bytes on this AMD64 ABI; the bound is
32 records. A timeout with no data is an observation, not success. Do not create
a success file through serial and label it graphical input. `evtest` and
`libinput-tools` are also absent from the retained package inventory.

## Expected artifacts and evidence boundary

Retain the new serial response interval, KWin support report and checksum,
DRM/input inventories, any real touch-event bytes, and the matching raw native
presenter resource/cursor/clear counters. If real panel captures are available,
retain before/after originals with their times and the actual action observed.
Require real image content before naming an artifact a desktop screenshot.
KWin's actual renderer report distinguishes the software-control result from
the intended VirGL path; installed drivers or nonzero frame counts alone do
not establish hardware acceleration or performance.
