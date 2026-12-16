# Automatic ISO launch decision contract

`exoboot/core/auto_iso_launch.h` is the fail-closed decision boundary for the
owner-requested explicit-Launch continuation. It distinguishes absent, empty,
nonbootable, x86-64 bootable, unsupported, architecture-mismatched, and
unreadable disk/ISO observations. It never opens a file, changes a disk, or
persists a machine profile.

On explicit Launch, a provider-confirmed bootable installed disk or attached
ISO proceeds with the existing boot order. If neither is bootable and no ISO
is attached, the decision requests the native FilePicker. An invalid selected
ISO, or an attached invalid ISO with no bootable disk fallback, produces a
reason-specific retry decision. Read errors are reported explicitly and are
never collapsed into “not found”. Cancel returns to the
selected machine without attachment or launch. A valid selected ISO may be
attached in RAM and continues the already explicit Launch request. After an
installation, a provider-confirmed bootable disk with no ISO bypasses the
picker.

The contract contains only two possible effects: start and attach ISO. There
is deliberately no format, overwrite, disk-write, or profile-persist effect.
It adds no Nyx root or route and does not change the existing explicit Launch
gesture.

## Why the Nyx modal is not wired by this change

The current Skrillex V1 handoff carries only a bounded machine-file path. The
current editor draft describes only architecture, vCPU count, and RAM. It has
no disk path, ISO path, boot order, or runtime media provider. The existing
`overlays/file_picker.h` styles native lists but does not return a selected
path. Finally, the production machine/runtime bridge that would bind selected
media and continue guest launch is not present.

Opening a new modal in that state would create a menu that cannot honestly
attach the selected image or boot the chosen machine. This change therefore
adds the shared decision contract and executable acceptance matrix only. The
next production hook must supply provider observations after real format and
x86-64 compatibility checks, implement a path-returning native picker, bind
only the decision’s bootable source mask to the selected machine, and consume
the decision before any launch effect.

The required picker presentation remains:

- title: `Выберите ISO для загрузки`;
- explanation: `Загрузочный образ не найден`.

Invalid selections must keep the picker retry path. Cancellation must close
the picker and return to the same selected machine. No picker path may format
or overwrite media, or save the machine profile to SD.

## Evidence boundary

The host and static AArch64 tests cover the decision matrix, cancellation,
read-error precedence, existing boot-order preservation, and the post-install
disk-only repeat decision. They do not inspect a real image, open the Nyx
FilePicker, attach media, launch Skrillex, install Ubuntu, or test a physical
Nintendo Switch.
