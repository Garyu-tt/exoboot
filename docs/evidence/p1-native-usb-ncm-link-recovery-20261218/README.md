# ConfigFS normalized link ownership and legacy recovery — 18 December 2026

## Actual failure and source

The saved physical attempt `usb-ncm-1db927ecd4bc492488e96a4a860c7ac5`
used helper `c92702945feedde7967b80dd49d3fa28c97e716848afe980689df0b71ac49a36`
and snapshot `f9cea0601b5b4a2b5ee957c1497498362aeca2a0f96af8212747dd26feacd3ce`.
Windows enumerated `UsbNcm` and ACM under the same physical composite parent;
the preserved serial owner recovered COM3. The guard nevertheless reported
`apply-failed`/`rollback-failed` before creating a challenge. No retention,
IP configuration, throughput, guest network or physical recovery success is
claimed by this patch.

The new link's literal target was
`../../../../usb_gadget/exoboot-p0/functions/ncm.p1`; `readlink -f` returned
exactly `/sys/kernel/config/usb_gadget/exoboot-p0/functions/ncm.p1`.
Function identity `15:23552` matched its recorded ownership, link identity was
`15:26633`, and all original inventory comparisons were identical. The old
guard incorrectly compared the literal link with the absolute creation path.

The complete 10,243-byte `failed-guard-01.tgz`, both raw serial excerpts and
`windows-enumeration.json` are copies of the root operator's preserved evidence.
`physical-verification.json` independently verifies all ten original sealed
files, the exact manifest hash, worker PID/starttime, original inventory
equality and failure phase. The old worker's live absence must still be checked
on the device; a historical archive is not evidence of its current absence.

[Linux 4.9 ConfigFS symlink.c](https://github.com/torvalds/linux/blob/v4.9/fs/configfs/symlink.c)
stores a target config item and constructs relative text when reading the link.
`primary-source.json` records that upstream blob and the relevant functions.
This primary source agrees with the actual physical path in the saved excerpt.

## Changes and invariants

For new transactions, the helper verifies the resolved target, records the
literal target and device/inode immediately after `ln`, and requires all three
in candidate and rollback checks. Original directories/ACM link still require
their exact original identities; attributes retain the preceding revision's
type/path/device/value check. A replacement NCM link to the same target is
refused before another detach, as is a different resolved target.

Independent review identified a new signal window between link creation and
recording its identity. A dedicated real-process test reproduced the failure.
The final change ignores parent INT/TERM only during the existing bounded
`ln` plus ownership-record section, then restores ordinary signal handling.
If the identity read itself fails, the guard does not guess ownership to
delete the object; it reports failure and keeps the lock. Kernel/controller
stalls remain outside a userspace restoration guarantee.

For the already failed legacy attempt, `recover-check` and `recover-failed`
accept the operator's original snapshot digest and freshly observed NCM link
device/inode and literal target. Only exact legacy helper `c927...` and its
observed failure phase with no challenge/restore are accepted. Both parent
and detached child check the original seal, completed and absent old worker,
quiescent guests, original inventory, existing lock, owned function/link,
MAC/interface and current UDC. The child also verifies its separately sealed
copy and unchanged old transaction records. It restores ACM only through the
bounded existing rollback and unlocks only after verified original inventory
and binding. The old sealed helper and manifest are never rewritten.

Full operator instructions are in
[native-usb-ncm.md](../../../tools/p1/native-usb-ncm.md).

## Reproducible offline results

| Phase | Result | Exact scope |
|---|---|---|
| Full suite before final signal-window fix | 45/45 PASS | Helper `7214798186b286647993b11da9855ab1a312b0dc2aa4c699acd52c6122e1fc2c`; normalized paths, ownership replacements, exact legacy reproduction/recovery, seal/worker/guest/object refusals, late child recheck, failure reporting and rollback. |
| Final targeted qualification | 7/7 PASS | Exact final helper `62e59a14422efbbd8363968dfca4a9091d60121976359ebe5bbf4a78be56898b`; signal window, failed identity read, TERM, repeated TERM, timeout, normalized confirm/restore and legacy sealed recovery. |
| Exact old helper negative control | Expected FAIL | `c927...` leaves `rollback-failed` with the normalized link. |
| Signal-window negative control | Expected FAIL | Pre-final `721...` leaves `rollback-failed` after TERM arrives between link creation and identity record. |

The suite now contains 47 cases. Do not relabel the two qualification phases
as a complete 47-case run on the final source. The raw controls archive includes
each phase's scripts, sealed snapshots, process/session evidence, command
results, modeled mutation logs and negative-control tracebacks. The JSON
receipts retain their exact tested helper and test hashes. The final targeted
test hash is `d38beb0bbb766e9cdf5a2430ffb172157529d967b4261f098d199d2729f52f28`.

The fixtures use ordinary files and actual detached shell processes, PTYs,
signals, deadlines and seal checks. Their ConfigFS shim now returns the exact
relative target form seen on the device. They do not operate physical USB,
load modules or configure a network. CI runs only the offline suite; its path
filter also includes the retained legacy fixture archive it reads.

```sh
sh -n tools/p1/native-usb-ncm.sh
python3 tools/p1/test-native-usb-ncm.py --output /tmp/new-ncm-normalized-controls
```

## Next physical condition

Only the existing device/serial owner may stage the reviewed new helper under
a fresh RAM path, reobserve the legacy link/function and absent workers,
run `recover-check`, and then explicitly request `recover-failed`. The old
operation lock and all sealed files stay in place until the worker verifies
ACM-only restoration. Save the actual new worker result and independently
confirm recovered ACM/host response before a fresh NCM capture. This evidence
packet does not claim that those subsequent physical steps were executed.
