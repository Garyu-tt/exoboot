# Read-only guest probe for p1-plasma-probe-v1

This is the guest half of the core profile in
`docs/evidence/p1-plasma-session-20261220`. Its target is an **already running**
stock Ubuntu desktop for p1, UID 1000, on seat0 and wayland-0. The archive's
desktop installation log records Python 3.12.3. The actual probe has only
been exercised through offline fixtures.

## Offline validation

Run from this directory. Tests read the pinned QEMU control archive in
the adjacent Ubuntu evidence directory.

```sh
python3 -B -m unittest -v
```

Tests replace all guest I/O with in-memory data. They isolate the original
KWin output from stock QEMU-control-03 using its pinned serial SHA-256, feed
the filtered lines through the existing renderer and session parsers and
check that llvmpipe stays classified as software. All other fixture fields
are artificial. Tests never save a wire transcript or create a run receipt.

## Future use inside the guest only

Use the existing root diagnostic terminal after verifying the system boot,
the running graphical user and the selected logind session ID. This is
unsuitable for an initramfs or diagnostic chroot. Preserve the runner record,
the exact serial prefix and its byte count and hash first. Select a fresh
32-character lowercase hexadecimal nonce absent from the prefix. Disable
command echo in the surrounding transport. The one invocation form is

```sh
/usr/bin/python3 -I -S -B /run/guest_probe.py --guest "$SESSION_ID" "$NONCE"
```

The transport and script staging are outside this tool. Record the guest
exit status independently. Use the exact serial capture including the
prefix, with the original host boot ID, runner PID and start ticks, monotonic
interval and guest boot ID as defined in the session checker README. Pin the
receipt SHA-256 independently before using the existing offline verifier.

```sh
python3 -B "$SESSION_CHECK_DIR/check_session.py" future "$BUNDLE" --receipt-sha256 "$RECEIPT_SHA256"
```

## Scope and disclosure

- The probe uses absolute diagnostic paths, no shell, no PAM login and no
  service starts. It runs the user diagnostics as UID/GID 1000 with a minimal
  environment pointing at the existing user bus. All busctl calls disable
  activation. It resolves four unique bus owners and verifies their Unix
  identities, command names and process start ticks before and after the
  support query. The qdbus destination is KWin's existing unique owner.
- The manager environment comes from the existing systemd user manager
  Environment property. KWin and shell are checked via their initial process
  environments. These values exist transiently in memory only. No raw
  environment is written. The private wire carries valid variable names,
  plus only the three exact permitted session values. Driver override names
  remain visible to the offline checker, which rejects them.
- PS includes only matching rows for KWin, plasmashell, Dolphin and Konsole.
  SUPPORT preserves selected original KWin lines required by the existing
  classifier. It omits unrelated configuration, display identifiers and
  extension lists. The accepted renderer and vendor formats are deliberately
  narrow. An unfamiliar renderer causes rejection. Never label this filtered
  excerpt as a complete original dump.
- Keep the serial transcript and receipt private. Publish only the offline
  verifier's result. The serial prefix is outside the collector's control
  and could contain unrelated sensitive data.
- One diagnostic gets at most 20 seconds and 1 MiB of stdout, with a shared
  180-second guest deadline for subprocesses. Retain the independent host
  deadline. The probe never retries. It discards stderr. On failure it emits
  only a failed stage marker, with the diagnostic status, 124 on timeout
  or 65 on invalid data or an I/O failure. This is an incomplete capture.
  Exit 0 means the guest collected the core record. The separate verifier
  still has to accept it.
- The probe does not run eglinfo, open a render node, launch an app or
  create a new graphical context. The optional EGLENV/EGLINFO pair remains
  absent. A successful KWin query or a named app process cannot establish
  client rendering, physical output, workload attribution or acceleration.
