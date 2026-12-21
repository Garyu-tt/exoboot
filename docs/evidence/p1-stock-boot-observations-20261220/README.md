# Passive Ubuntu boot observations

This checker reads an existing local serial prefix. It reports boot messages
that can be seen before an interactive session. It neither contacts a target
nor runs a guest program. No guest text, paths from the guest, usernames,
command lines, hostnames or machine identifiers are included in the output.

## Evidence

Line numbers are one-based raw LF record numbers. The six historical byte
lengths and hashes are pinned in [check_stock_boot.py](check_stock_boot.py).
The [historical report](historical.json) has separate records for each source.

| Public source | Observations | Limit |
|---|---|---|
| S34, 26,638 bytes | Read-only root at 394, init-bottom at 397 and PID 1's autofs4 notice at 398 | No systemd version message |
| S35, 27,080 bytes | Five MMIO registrations at 197 and 199–202, read-only root at 388, init-bottom at 391, systemd 255.4 at 393, x86-64 at 394, Ubuntu 24.04.5 at 396 and transient machine ID notice at 400 | No observed writable remount, coldplug completion, guest DRM or input registration, login manager or desktop |
| S30 diagnostic, first 25,417 bytes | GPU range at 188, diagnostic init at 368, virtio_gpu on the matching MMIO device at 388, deferred console takeover at 389, framebuffer at 390 | Separate diagnostic boot. No installed root observation |
| S31, 28,108 bytes | Kernel panic at 383 | The checker stops at the first panic |
| QEMU systemd, first 36,215 bytes | Writable root remount at 407, coldplug trigger completion at 418, logind at 464 and multi-user target at 468 | Ends with the serial getty banner. No SDDM success recorded |
| QEMU Plasma control 03, first 40,638 bytes | DRM modprobe unit at 425, writable root remount at 436, coldplug trigger completion at 438, udevd at 467, logind at 503, SDDM at 507 and graphical target at 511 | Stops at login at 517. No virtio_gpu initialization or UID 1000 manager start is established by this prefix |

The QEMU control 03 byte boundary and SHA-256 match the pre-input record used
by the [session checker](../p1-plasma-session-20261220/README.md). The S30 and
QEMU systemd comparison prefixes end at complete lines before any later
diagnostic transcript. The QEMU transports differ from S35. Their command
deviation is expected. No records are combined across runs.

## Reproduction

Use Python 3.9 or later and run from this directory in the Exoboot evidence
tree. The historical argument is the directory containing the public evidence
folders. The tests use synthetic records and the same public prefixes.

```sh
python3 -B -m unittest -v test_stock_boot
python3 -B check_stock_boot.py historical .. | cmp - historical.json
python3 -B check_stock_boot.py prefix "$LOCAL_COPY" --plan S36 --bytes "$COUNT" --sha256 "$PREFIX_SHA256"
```

For a future prefix supply an independently recorded length and SHA-256 of
the original bytes before any input. The prefix must start with the early
boot log and include the kernel release. Use one regular file of known
origin. The checker reads at most 2 MiB, accepts at most 65,536 complete
records of at most 16,384 bytes each and ignores an incomplete final record.
It accepts LF, CRLF and the doubled CR before LF seen in systemd status
output. It removes SGR colour codes and ignores unprintable rows, including
cursor motion. It stops at recognised interactive boundaries or a panic.

A mismatched seal, unsupported kernel release, repeated boot header,
duplicate MMIO registration or malformed input bounds produce exit status
2. Exit status 0 means the observations could be extracted. Failures and gaps
can be present in a successfully parsed record.

## Separate command and device comparisons

The v2 report requires an explicit `--plan S35` or `--plan S36` for a new
prefix. `comparison.reference` is the caller's choice. `exact_command` is the
independently matched serial command shape or null. Neither identifies a
physical run. S34 also used the S35 command shape. S36 is a proposed plan
with synthetic serial coverage only.

| MMIO role | Range | IRQ | S35 index | S36 index |
|---|---|---:|---:|---:|
| Root block | 0xf0000000–0xf00001ff | 5 | 0 | 0 |
| User network | 0xf0002000–0xf00021ff | 7 | 1 | absent |
| VirtIO GPU | 0xf0003000–0xf00031ff | 9 | 2 | 1 |
| First input slot | 0xf0004000–0xf0004fff | 10 | 3 | 2 |
| Second input slot | 0xf0005000–0xf0005fff | 11 | 4 | 3 |

The [S36 candidate](../p1-stock-installed1280-candidate-20261220/candidate.py)
has 30 arguments, 1,040 bytes including NULs and SHA-256
`fdbb834aa9efd8de741ffcfb0e60666f1116df6a17f2857148ea6fd03f0a8814`.
The tests check its pure `profile()` and `target()` functions.
Skrillex 5cb0883777e67d136f34a49ddf9641c0df5a9669,
`tools/linux/replay.c` lines 601–614, concatenates disk, media, network,
GPU and two input arguments from the corresponding replay headers, then
appends the custom command. S36 omits media and network. Its custom command
adds `console=tty0` before the S35 console and appends `fbcon=nodefer` and
`modules_load=virtio_gpu,virtio_input` in that order.

`command_matches` compares the complete command. Independently,
`registration_sequence_matches` compares the actual registration rows,
including transport numbers, addresses, order and IRQs. Missing records
are listed in `missing_mmio`. An unrecognised range or IRQ becomes
`other`. An extra network registration, wrong index, malformed record
or wrong order prevents a sequence match. A match refers only to the
retained prefix. It cannot establish current device liveness or prove
the absence of networking through another path.

## Interpretation

- `ordered_core` ends at the first missing, repeated or out-of-order core
  step. The core ends at the Ubuntu welcome banner. `observed` contains
  first record numbers and counts for directly matched events. Counts include
  duplicate console and PID 1 notices and do not count unique executions.
- `deviations` covers observed order conflicts, mismatched command or
  root records, transport mismatches and selected failures. `unobserved`
  lists tracked milestones without an exact matching record. Silence,
  localization, clipping, redirection or a later phase can all cause a gap.
  Optional diagnostic records are included only when present.
- The legacy S35 family marker includes the five serial MMIO arguments and
  the [stock command](../p1-guest-3d-interval-20261220/check_submits.py).
  It accepts the documented optional tty0, framebuffer and main-system
  module requests from the [stock route](../p1-stock-plasma-route-20261220/README.md).
  The flag records only establish that those arguments appeared. The exact
  S35 comparator requires the original command without those additions.
- The remount line reports the root's read-write transition. Disk identity,
  a fresh COW, capacity, kernel and initrd integrity and host ownership need
  independent evidence. The serial digest cannot authenticate its own source,
  detect all prior input or distinguish an exact replay of a valid message.
- Coldplug trigger completion, service startup and kernel device registration
  are separate observations. Device probes can race trigger completion.
  A completed modprobe unit for DRM alone says nothing about virtio_gpu.
  The GPU and input matches require an earlier device registration with the
  expected range and IRQ and a matching transport index in the later record.
  An input path shows a kernel input registration on that slot. Proving the
  virtio_input driver symlink or actual input delivery requires other evidence.
  Optional module insertion messages and both input slot recognizers have
  synthetic coverage only. No physical input result is claimed.
- The systemd UID 1000 manager recognizer is also synthetic. A started unit
  describes a past event. SDDM, logind and the graphical target do not settle
  the active seat, session type, compositor, panel contents or renderer.
  Those remain separate checks. No serial event here authorizes a live run.
