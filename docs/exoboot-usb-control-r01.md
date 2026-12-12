# EXR USB Control R01 (private hardware trial)

This is an opt-in, cable-local diagnostic/control mode, not a remotely
reachable network service or an always-on BMC. Choose Remote Management >
Start USB control session on the device. Both volume buttons cancel. Disconnect or
transport failure ends the session; power actions are executed only after
a successful reply and USB teardown. The protocol has CRC32 and sequence
checks, not cryptographic authentication; physical session consent is
required. Never use it on an untrusted USB host.

The operator supplies exoboot/usb-id.bin (two little-endian uint16 values).
1209:0001 is explicitly reserved for private testing by pid.codes:
https://pid.codes/1209/0001/
It is not globally unique and must not be redistributed or manufactured.
A permanent Exoboot ID must be allocated before distribution.

EDCI and XDCI share the existing vendor-specific EP1 bulk descriptors;
XDCI gets an explicit enumeration path with the same strict EP0 allowlist.
A single outstanding OUT transfer is polled, not resubmitted on timeout.
Existing UMS/HID selection is retained. USB controller/SD/DMA coexistence
and physical enumeration are not yet verified on Tegra. No auto-start.

Host: Python 3, PyUSB + libusb-1.0 backend; Windows requires the vendor
interface to be bound to WinUSB/libusbK (not UMS, HID, or Nintendo RCM).
Use only the actual selected test VID/PID; disconnect other test devices.
Run from tools/exoboot:
  python usb_control.py --vid 0x1209 --pid 1 ping status probe exit
Other commands: exit, reboot (cold), poweroff. An ACK is acceptance, not
proof a power transition completed. Re-enter USB Control after restart.
Probe invokes the existing SHA-256-pinned R227 diagnostic, powers down A57
and returns all 87 mailbox words; a completed transfer is not a hardware
PASS. The host checks all 33 fields in the firmware's R227 pass predicate;
the other 54 mailbox words are reported but intentionally are not additional
requirements. It also checks that the completion word returned by probe agrees
with the snapshot. A strict PASS is printed only when all predicate fields
match. Otherwise the verdict is DIFFERENT, foreground ownership is ended, and
the host exits nonzero. It does not run arbitrary uploaded code or profile 13.

A response with valid identity, CRC and nonzero device status is a deterministic
rejection: the sequence is advanced once, the rejected operation is never
retried, and the session remains usable for one sequenced exit. A short transfer,
timeout, bad identity or bad CRC leaves transport state uncertain and makes the
session terminal; the host does not guess a sequence or send another mutation.

Stage commands stage-nyx:FILE and stage-runtime:FILE upload up to 2 MiB
in 4096-byte chunks; target slots are exoboot/usb-nyx.bin and
exoboot/usb-skrillex.bin. SHA-256 of source and disk readback must agree
before publishing a new candidate. Existing .part/.bin files are not
overwritten. Interrupted stage may leave .part; inspect before removing.
No automatic activation, arbitrary memory/file access, NAND writes,
screenshot streaming or guest-session continuity in R01. Next version
should integrate safe candidate activation/rollback, larger bundle
streaming, async CCPLEX start/stop and mailbox reads for R228+.

## Obsidian integration
Based on R19 a1046ed0. The Remote sidebar page uses the standard vertical
rows and reports waiting, connected and session-ended states. Exclusive
USB ownership includes UMS, HID and Remote. The legacy Preview is not
instantiated. Install the frontend only as bootloader/sys/exoboot-nyx.bin;
keep the separate recovery nyx.bin intact. The boot payload is unchanged.

Validation: devkitARM full build passes, frontend size 494205 bytes,
SHA256 2950c27a873c50d7b250f45546cc35d2211b8ab74ff13b29b17df446cbba0a48.
797 C frame checks, 6 mocked Python/telemetry tests, 20 native route
checks, 7 geometry checks and USB ownership regression pass.
Physical USB enumeration, transfers and power transitions remain untested.
