# A separate EGL measurement in the stock S36 session

The old prefix reader accepts 17 markers. The session parser also understands
an EGL environment and the output of a Wayland client. Including both makes
19 markers. The original prefix check rejects that response. This directory
defines a separate, strict record for the 19-marker form. Existing readers,
receipts and historical observations remain unchanged.

## Scope

All results here come from offline tests. No session or render node was used.
The [original probe](../p1-plasma-session-20261220/PROBE.md) remains suitable
for the core session check. A software KWin response can satisfy that check.

[build_egl.py](build_egl.py) derives a single diagnostic from a pinned copy
of the original. It checks the seat, session, buses, compositor and shell,
then requests KWin support information. In the guest, the diagnostic runs the
original x86-64
`/usr/bin/eglinfo -B -p wayland` once under p1. The existing per-command
and overall guest deadlines remain in force. It rechecks the Wayland socket
path and filesystem identity at three points and repeats the process owner
and boot checks. A failure returns a stage and status. A failed stage
cannot yield a positive pair.

The client uses a small explicit environment with WAYLAND_DISPLAY=wayland-0.
There is no inherited WAYLAND_SOCKET. The environment projection is made
from the actual mapping passed to the subprocess. Only the session properties
retain their values. Supplementary groups are limited to video and render
when already assigned to p1. No user or group database is changed. The
diagnostic measures this client under these conditions. Another application
may choose another backend.

## Reproduce locally

Run from this directory in a complete Exoboot checkout. The build command
only reports the derived source length and SHA-256. Tests replace guest I/O
with memory fixtures and keep synthetic archives in temporary directories.

```sh
python3 -B build_egl.py
python3 -B -m unittest -v test_egl
python3 -BO -m unittest -q test_egl
```

All ten synthetic tests passed on Windows and Linux with both invocations.
The generated source has 12,304 bytes and SHA-256
`59f1e2fd75ea6a0a62e4dfc80d6d34acab09d3412bfb693fb5012b793ab4d5eb`.
Keep it outside the original guest disk. The historical probe and its integrity record cannot be substituted for this version.

## Evidence contract

The receipt envelope stays `p1-plasma-probe-v1`. The link must have schema
`s36-prefix-egl-v2` and name the separately measured diagnostic
`/run/guest_probe_egl.py`. All 14 core records must precede EGLENV and
EGLINFO, followed by RECHECK. Each of the 17 internal statuses must be zero.
The begin and end markers bring the total to 19. Missing, duplicate, reordered
or extra records fail. The recorded environment must equal the diagnostic's
exact projection. The client must report only Wayland and at least one
recognized renderer profile.

Use the [original session reader](../p1-plasma-session-20261220/README.md)
to retain session.json. Supply the original stock boot record, full private
serial prefix and actual argument vector. The proof uses the same pinned
[wide-y candidate](../p1-stock-plasma-wide-20261221/README.md) at all four
ownership checkpoints. With separately retained hashes, check the prefix
first. Keep serial and raw client data private.

```sh
python3 -B check_egl.py prefix "$BUNDLE" --link-sha256 "$LINK" --receipt-sha256 "$RECEIPT" --binary-sha256 "$BINARY"
python3 -B check_egl.py interval "$BUNDLE" --link-sha256 "$LINK" --receipt-sha256 "$RECEIPT" --binary-sha256 "$BINARY" --interval-sha256 "$INTERVAL"
```

The interval checker requires the exact successful prefix output in
`prefix-egl.json` and existing wide-y submit output in `submits.json`.
It rechecks both and independently requires two eligible device samples
strictly inside the observation window before the response. A positive
renderer pair requires KWin and every returned client profile to identify
VirGL candidates. Mixed and software results remain explicit.

## Limits

The filesystem inode does not identify a connected peer. The diagnostic
buffers output until the session recheck. The device interval can include
work from other processes. It cannot prove overlap with the lifetime of
eglinfo or attribute a draw to it. The joint report leaves physical origin,
client attribution, panel visibility and hardware acceleration unverified.
Application evidence needs separate process, context, draw and display
observations.
