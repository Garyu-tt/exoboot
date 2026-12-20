# Offline Plasma evidence check

Run here with Python 3 and the existing [renderer checker](../p1-g03-native11-physical-20261219/renderer_report.py) (SHA-256
`e340efb238408e178f03be2d9f4f9e1e32a564d6da015061e4025b17855e36df`).
The checker reads local files. It contains no collection or launch commands.

```sh
python3 -B -m unittest -v
python3 -B check_session.py historical ..
python3 -B check_session.py future "$BUNDLE" --receipt-sha256 "$INDEPENDENT_RECEIPT_SHA256"
```

The historical check pins control03 result and prior review, checks all ten
listed artifacts, the serial prefix and nine ordered complete-line markers.
It reads the actual KWin report, user processes, seat and selected manager
environment from that transcript. Its renderer was llvmpipe. The active seat
and manager's Wayland value come from different queries. Explicit
`loginctl show-session Type`, both bus owner checks, a per-process override
audit and a Wayland client renderer remain unknown. The archived PNG review
belongs to QEMU. The pinned S33 terminal observation reports status 3, zero
resource frames and no KDE proof. Its graphics handoff describes future work.

## Contract for a future capture

Preserve the original runner record separately. Obtain the receipt SHA-256
from an independently retained record. Check its host boot ID, PID, start
ticks and interval against that runner. A self-supplied digest protects
against accidental change only. The checker cannot authenticate the source,
watch a command run, or establish that a collector omitted nothing.

The directory holds `receipt.json` (up to 8 KiB) and `serial.log` (up to 16 MiB).
The receipt fields are as follows.

- `schema` is `p1-plasma-probe-v1`. Record `host_boot_id` and `guest_boot_id`
  as lowercase UUIDs, `host_pid`, `host_start_ticks`, `start_monotonic_ns` and
  `end_monotonic_ns` as positive integers on the same host clock.
- Record `serial_sha256`, `serial_prefix_bytes_before_input` and
  `serial_prefix_sha256_before_input` over the exact stored bytes. Select a
  fresh 32-character lowercase hexadecimal `nonce` absent from that prefix.

Use the direct serial response after the prefix, with a leading newline, echo
off and color disabled. The first complete marker is
`P1-PLASMA-BEGIN:<nonce>`. Each output is immediately **followed** by
`P1-PLASMA-<TAG>:<nonce>:<exit_status>` on a line of its own. Preserve the
actual command status, including failures and timeouts, before formatting
any result. The last line is `P1-PLASMA-END:<nonce>`. LF and CRLF are accepted.
Retain the original command transcript and scope privately for review.

| Tags in wire order | Required output |
|---|---|
| BOOT, PID1, SDDM | Guest boot UUID, PID 1 comm, active state of SDDM |
| LOGIND | Selected session's original `loginctl show-session` fields Id, User, Name, Seat, Class, Type, State, Active, Remote and Leader |
| LOGIN1 | System bus GetConnectionUnixProcessID for org.freedesktop.login1 |
| TARGET, SOCKET | p1 user manager's active state of plasma-workspace-wayland.target and a successful silent socket check for /run/user/1000/wayland-0 |
| PS | `ps -u 1000 -o pid=,comm=` in the guest |
| KWINBUS, SHELLBUS | p1 user bus GetConnectionUnixProcessID for org.kde.KWin and org.kde.plasmashell |
| MANAGER, KWINENV, SHELLENV | Filtered user manager, KWin and plasmashell environments as below |
| SUPPORT | Original p1 qdbus org.kde.KWin /KWin supportInformation |
| EGLENV, EGLINFO | Optional pair, actual p1 client environment immediately before exec and original `eglinfo -B -p wayland` output with its own status |
| RECHECK | Guest boot UUID again |

Each nonempty row of the future UID 1000 process table must have a unique
positive PID in decimal notation. PID 1 and the system login1 process
cannot appear in that table. The other bus owners must match their
respective KWin and shell rows. Two separate Dolphin processes may share
a command name. These consistency checks do not prove executable identity,
visibility or process continuity across observations.

Use the standard busctl reply format `u <pid>` for each call to
org.freedesktop.DBus at /org/freedesktop/DBus. The user bus is the existing
one at /run/user/1000/bus. The desktop owners must match their guest process
IDs. Keep diagnostics separate from raw command stdout.

For each environment collect only the measured effective UID on the first
line, followed on that line by a space and measured PID for KWin and shell.
Then provide every variable **name** on its own line. Include values only for
XDG_RUNTIME_DIR, XDG_SESSION_TYPE and WAYLAND_DISPLAY in NAME=value form.
Filter before serial transmission. Never retain a full environment. KWin may
start before its Wayland socket exists. This contract targets the stock p1
user on seat0 and wayland-0. The override filter rejects common loader, Mesa,
KWin, Qt and driver controls conservatively. Clean names alone cannot rule out
unseen overrides, configuration changes or a modified guest.

Exit 0 means the supplied checks passed. An omitted client pair leaves the
client renderer unknown. Exit 1 preserves nonzero client statuses. Invalid,
overridden or failed core captures are rejected. The output excludes raw
environment, service replies, nonces and renderer text.

Konsole or Dolphin process presence, a successful client renderer query and
two VirGL strings are separate observations. Verify a real application update
on the panel, guest render node use, successful SUBMIT_3D activity attributed
to that workload, and the same runner's nonsoftware VirGL backend separately.
The physical and acceleration flags always stay false.
