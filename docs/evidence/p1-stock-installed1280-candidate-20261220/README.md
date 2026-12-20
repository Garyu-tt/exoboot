# Installed1280 stock boot candidate and bounded CPU controls

The ARM64 candidate loaded the **original** kernel, expanded stock initrd and
compressed base with a fresh 128 MiB COW in QEMU user mode on Linux AMD64.
Both independent controls stopped at exactly 262,144 retired guest instructions
and 32 calls. The empty guest log, zero guest disk reads and writes and zero
accounting faults are expected at this early stop. No graphical backend,
physical device, systemd or desktop was exercised. A third fresh run of
`cpu_control.py` reproduced the same normalized result.

## Candidate inputs

The local build used Skrillex `5cb0883777e67d136f34a49ddf9641c0df5a9669` and
the Exoboot source snapshot recorded in the manifest. The opt-in GPU counter
support in the build tools is in Exoboot `e63ec78ebc76b62b729f23ebd6fd159858f47b91`.
The installed1280 build used the experimental AMD64-v1 CPU profile, dense
two-way cache, fixed-cache v2 diagnostics and GPU submit v1 diagnostics.
The 668,536-byte binary is pinned separately from the active G06 diagnostic.
No G06 component was replaced. The complete package, source identities,
binary, manifest, file list, command record and 322 recorded streams are
checked against the saved build. Its 46 nonzero results were expected by the
original build audit. Exact file hashes bind this control to that audit.
They do not guarantee identical binaries with different build paths.

`cpu_control.py` requires a local trusted copy of that build and its matching
ARM64 loader, EGL and VirGL library directories. Use QEMU 10.2.1, a Linux
filesystem, Python 3.10+ and two **new** private output directories.
The input archive contains 11,561,984 bytes of uncompressed prefix followed
by gzip data. The expanded result is exactly 38,792,704 bytes with the S35
digest. The immutable disk is checked before and after each run. Each
directory holds an independent new 134,164,480-byte overlay. Only the five
positive, strictly increasing runtime timestamps are normalized. The exit code
of 3 alone is inconclusive. The full remaining log including the instruction
budget stop, final guest IP, cache statistics and disk counters must match.

~~~sh
python3 -B cpu_control.py "$BUILD" "$EGL_LIB" "$VIRGL_LIB" "$KERNEL" "$PACKED" "$BASE" "$LEFT"
python3 -B cpu_control.py "$BUILD" "$EGL_LIB" "$VIRGL_LIB" "$KERNEL" "$PACKED" "$BASE" "$RIGHT"
python3 -B candidate.py "$BUILD" "$KERNEL" "$PACKED" "$BASE" "$LEFT" "$RIGHT" | cmp - report.json
STOCK_CONTROL="$LEFT" python3 -B -m unittest -v test_candidate
STOCK_CONTROL="$RIGHT" python3 -OB -m unittest -v test_candidate
~~~

The test using a private control skips if STOCK_CONTROL is unset. Supplying
two separate paths alone cannot prove independent execution. Review the
original receipts. Do not publish the inputs or raw output.

## Proposed physical argument vector

`candidate.profile()` is a data structure only. It fixes a possible S36
layout with a new overlay and no user networking. It retains the original
systemd graphical target and stock root UUID, requests the two main-system
VirtIO modules and enables tty0 with serial last. The earlier evdev names
and their live device numbers need reconfirmation before use. The QEMU
controls omit physical input, output, RTC, host randomness and serial input.
They do not validate device availability or guest output orientation.

The proposed NUL-delimited vector is checked with the independent
[installed interval parser](../p1-guest-3d-interval-20261220/check_submits.py).
Its 1,040 bytes are intended for local generation by a future RAM launcher.
It is never a single serial queue message. The parser accepts 30 entries
including the loader. No launch, prior-run closure, free-memory measurement,
COW mount, target owner, panel orientation or hardware acceleration is
asserted. Keep the [separate memory admission](../p1-stock-installed1280-preflight-20261220)
and all predecessor, runtime and device checks.
