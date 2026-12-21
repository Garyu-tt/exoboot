# G04 physical Xorg usage path passed, 2026-12-20 UTC

The [one readiness delivery](G04-DRIVER-0202.md) ran on Switch Lite
with Native12 and the preserved original Ubuntu disk. The guest verified
/init, BusyBox and both modules. At 02:13:16 the observer had received
G02_GUEST_READINESS_BEGIN. All six expected topology records matched,
including card0, virtio1 on the GPU MMIO transport and the 6291456-sector
read-only virtio0 disk. The kernel reported an ext4 mount without journal
at 284.381672 seconds. No G03 recovery script or second delivery was needed.

## Guest responses

At 02:38:06 the guest had verified the original server, modesetting
driver, glamoregl and three client tools against the [six Ubuntu ELF
digests](../p1-g03-native11-physical-20261219/G03-XORG-HELP-2330.md).
The next two reads illustrate the difference between help and readiness.

| Observer time | Serial bytes | Verified evidence |
| --- | ---: | --- |
| 02:41:21 | 62257 | Partial stderr after the complete empty stdout |
| 02:41:40 | 66292 | Both full streams, guest exit status 0 |
| 02:42:44 | 66492 | G02_GUEST_READINESS_COMPLETE and new shell prompt |

The guest invoked /usr/lib/xorg/Xorg -help with a 60 guest-second timeout.
The SHA-256 recomputed from all 6666 stderr bytes after CRLF normalization
is `0efe03b4ce1d1a9c30cee92d07b8c86426b88d3fcb52abeb7ad75423f8a8997b`.
It matches both the original file digest printed by the guest and the
earlier independent AMD64 readback. The guest rechecked its read-only
mount and unchanged active VT before reporting completion.

All three logs in the 28 private observations up to the prompt matched
the corresponding byte prefixes. The last of 435 validated samples
reported 3481685867 instructions, 431496 calls and no accounting fault.
The 718 presenter frames included 716 resource frames and two clears.
No X server, guest application pixels or acceleration are established by
this observation.

| Private record at the prompt | SHA-256 |
| --- | --- |
| snapshot.json | 167d6805e2be03c3b974dd781c892b278aa486810d5002c33c740141616b395c |
| serial.log | 3d1c3ebd702e8a2b1d26385be6849456c7cab2d6af181328eda1113b45ea41fe |
| runner.log | 7cad7c00aa12f76e1568a8ba9eedf56a544a4153d9086b764fd208d587a765f1 |

## Reproduce the offline verification

Use the private observer directory as OBS. The tests exercise the
original and corrupted records entirely in memory. All four passed
under Python 3 with and without optimization.

```sh
export G04_START_SNAPSHOT="$OBS/proof-20261220T021830.212253Z"
export G04_HELP_SNAPSHOT="$OBS/proof-20261220T024244.064449Z"
python3 -B verify_g04_readiness.py "$G04_START_SNAPSHOT" --started-only
python3 -B verify_g04_readiness.py "$G04_HELP_SNAPSHOT"
python3 -OB -m unittest -v test_g04_readiness
```

0052 verified the same live owner, exact 66492-byte prefix and prompt,
and only the expected FIFO handles. The host accepted 0053 for xsetup
once at 02:43:10. The next guest checkpoint is G04_XORG_SEALED. No
further readiness or setup delivery is allowed.
