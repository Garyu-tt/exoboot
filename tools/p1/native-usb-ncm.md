# Native USB CDC-NCM on the preserved RAM host

`native-usb-ncm.sh` adds one standard Linux ConfigFS NCM function beside the
existing ACM serial function. It uses the host's built-in USB implementation
and Windows' existing class driver. It does not configure IP addresses, routes,
NAT, Wi-Fi, file transfer, a guest NIC, or any disk. Those are subsequent gates.

This operation re-enumerates the physical USB composite device. The sole owner
of the existing Companion/MEAPI serial connection must perform it after all
guest runners have stopped. Keep that same connection manager: do not open a
second serial owner. The COM number may change during Windows enumeration.
No SD, boot slot, common IPL, persistent configuration or descriptor is written.

## Preconditions and actual scope

The helper is deliberately specific to the accepted RAM host and S30 receipt:

| Check | Requirement |
|---|---|
| Host and storage | Root, actual ConfigFS filesystem, canonical `/run/p0` on rootfs/ramfs/tmpfs; evidence and helper are in RAM. |
| Physical identity | Live boot ID equals the supplied S30 boot ID and `sample-30/host-boot-id`; the gadget serial equals the device-tree serial. |
| Completed guest | `sample-30/raw-status` is a regular bounded decimal status file; `runner-pid` agrees; that PID and every other recorded sample PID are absent from `/proc`. A nonzero final status is allowed and is not relabelled as a pass. |
| Historical identity | Supply the exact original `/proc/PID/stat` captured while S30 ran, its SHA256 and original starttime. A currently running unrelated process is never used to reconstruct it. |
| Existing gadget | Exactly `exoboot-p0`, bound to `700d0000.xudc`, with the original ACM function and link in `configs/c.2`; NVIDIA `0955:7020`, original composite descriptors, configuration and strings. Unknown or absent nodes are rejected. |
| Inventory | Original directories and the ACM symlink retain their device/inode identity and the link retains its literal target. Each ConfigFS attribute retains its regular-file type, path, device and exact bytes; its unpinned inode may change on lookup. Only the new `functions/ncm.p1` and `configs/c.2/ncm.p1` are admitted. |
| Fresh operation | New 32-hex-nonce attempt directory, SHA-sealed snapshot at most 300 seconds old, no active guard, single-use start. |
| Addresses and deadline | Two different locally administered unicast MACs, lower-case colon notation; deadline 15–600 seconds. |

Read the live process inventory independently before capture. The sample PID
gate covers recorded launches; it is not discovery of every possible external
program using USB. During a pending transaction, do not start a guest, another
gadget operation or a competing owner.

The device kernel configuration previously recorded `CONFIG_USB_CONFIGFS_NCM=y`;
the Windows inventory contained the Microsoft UsbNcm driver. Those observations
justify trying the existing interface. They do not prove successful enumeration,
carrier, throughput, routing or guest networking. The portable tests below do
not exercise ConfigFS, the controller, physical USB or Windows.

## Capture, then start

Use the reviewed helper bytes. Record their SHA256 alongside the build/source
identity. All placeholders below must come from the actual current receipts;
do not reuse a completed attempt directory or a historical launch command.

```sh
B=/p0/busybox
SCRIPT=/run/p0/native-usb-ncm.sh
ATTEMPT=/run/p0/usb-ncm-<fresh-32-lowercase-hex-nonce>

"$B" sh "$SCRIPT" capture "$ATTEMPT" \
  <actual-host-boot-id> <completed-S30-runner-pid> <original-starttime> \
  /run/p0/<verified-original-S30-process-stat> <original-stat-sha256>
```

`capture` does not mutate ConfigFS. It creates a private evidence directory,
copies the exact helper and historical process identity, records the original
gadget and final sample-file hashes, and returns `snapshot_sha256=...`.
Read the evidence and save the returned digest before starting. On a refusal,
retain that attempt as evidence and resolve the stated mismatch; do not remove
a guard or bypass a check to reuse it.

Within 300 seconds, start through the existing serial owner:

```sh
"$B" sh "$SCRIPT" start "$ATTEMPT" \
  <returned-snapshot-sha256> <device-mac> <Windows-side-mac> 180
```

Start acknowledgement means only that the detached worker was requested. The
worker uses `setsid`, ignores HUP, redirects stdin to `/dev/null`, and saves
stdout/stderr in RAM. It verifies its real session/TTY/file-descriptor state,
the sealed request and the unchanged inventory again before any detach. All
ConfigFS writes/create/link/remove operations use the existing BusyBox timeout
with a three-second TERM deadline and one-second KILL grace.

The worker temporarily unbinds UDC, creates NCM with the supplied MACs, adds the
one NCM link, and rebinds the same UDC. It leaves the original ACM link, port
number, descriptors and strings intact. A successfully re-enumerated candidate
must also expose a `usbN` interface with the expected device MAC. The selected
name is recorded in `interface`; do not assume it is `usb0`.

ConfigFS returns a synthesized relative target for its new link even when
`ln -s` received an absolute function path. Immediately after creation, the
helper verifies that the resolved target is exactly its owned NCM function,
then records the actual literal target and link device/inode. Candidate and
rollback checks require all three to remain unchanged. A replacement link to
the same function is refused before a further UDC detach.

## Confirmation through the recovered serial connection

Allow the existing connection manager to reacquire the composite device and
ACM function. Use the same physical serial number to distinguish it from other
devices. If ACM does not recover, send no blind confirmation: the detached
worker rolls back when its recorded monotonic deadline expires.

The post-rebind challenge is created only after the actual UDC state reports
`configured`. Through recovered ACM, inspect:

```sh
"$B" cat "$ATTEMPT/state" "$ATTEMPT/challenge" \
  "$ATTEMPT/interface" "$ATTEMPT/deadline.uptime"
```

Independently save a Windows JSON receipt that associates both the recovered
ACM function and the new network function with this physical composite parent.
For the network function, record the PnP instance, driver/service `UsbNcm`,
actual adapter identity/MAC and driver status. For ACM, record the real COM
number and successful command response. Hash that exact saved receipt. A
preexisting laptop Wi-Fi, VPN, virtual adapter or DriverStore file alone is not
NCM-enumeration evidence.

Only after these observations, submit from the recovered host serial TTY:

```sh
"$B" sh "$SCRIPT" confirm "$ATTEMPT" \
  <fresh-challenge> <saved-Windows-receipt-sha256>
```

The helper requires its controlling input to be `/dev/ttyGS0`, the fresh nonce,
the deadline and the configured UDC. It validates the receipt digest's syntax;
the operator is responsible for verifying and preserving the Windows receipt
contents. The worker independently revalidates the candidate before writing
`retained`. A successful `confirm` command alone is not retention. Read the
final `state`, `worker.result-reason` and `confirmed.*` evidence.

After `retained`, the worker exits and leaves NCM available. Its operation lock
remains to identify ownership. IP addressing, a link probe and any existing
Windows NAT association are separate explicit operations. Do not replace or
delete existing NAT or unrelated adapter configuration to make NCM enumerate.

## Automatic recovery and later rollback

An apply failure, missing/invalid confirmation, deadline expiry, or worker
TERM/INT triggers rollback. HUP does not terminate the worker. During bounded
cleanup, repeated HUP/INT/TERM are ignored so a second signal cannot interrupt
the UDC restoration between detach and rebind.

Before disconnecting a bound candidate, rollback verifies the complete original
inventory and the ownership of its new function/link. This also rejects a
replacement or dangling function symlink. If an unrelated owner changed the
gadget, it reports `rollback-failed` without initiating a new detach. It does
not erase the other owner's objects or claim recovery.

For its unchanged owned candidate, rollback unbinds UDC, removes only its NCM
link/function, compares the original inventory, rebinds the original ACM-only
configuration, and verifies UDC and the exact inventory again. Only then does
it release its operation lock and report `rolled-back`. The serial owner must
still observe Windows re-enumeration and a real host response; a ConfigFS bind
is not proof of a functioning Windows connection.

An operator can request early rollback while waiting, or restore a retained
candidate later using its same challenge:

```sh
"$B" sh "$SCRIPT" rollback "$ATTEMPT" <recorded-challenge>
```

The retained path rechecks the sealed snapshot and absence of guest runners,
then starts another detached restoration worker. It is also single-use. Read
`state`, `restore.result-reason` and `restored.*` after the request. Stop other
guest activity first; do not disconnect a link carrying an active guest's
network/storage operation.

The recovery is a bounded userspace transaction, not a guarantee against a
stalled kernel/controller, power loss or a failed original UDC rebind. Such
failures remain `rollback-failed`, preserve the lock and raw evidence, and
require the established device recovery path. Never remove the lock or repeat
a mutation merely because the acknowledgement or serial connection was lost.

## Explicit recovery of the sealed legacy normalized-link failure

The physical attempt on 2026-12-18 proved NCM enumeration with Windows'
`UsbNcm` driver and recovery of ACM, but the old helper refused its own
normalized link before producing a confirmation challenge. Its state remained
`rollback-failed`, with both functions still bound. This was an apply/rollback
failure, not successful guarded retention or a network-throughputput result.

The new helper has a separate recovery entry point for exactly the previous
helper SHA256
`c92702945feedde7967b80dd49d3fa28c97e716848afe980689df0b71ac49a36`.
It does not replace or execute the old sealed `guard.sh`, change its manifest,
invent a challenge, or remove the ownership lock manually. Use a new reviewed
RAM path for the new helper and retain the complete old attempt as evidence.

Before requesting recovery, the sole operator must independently observe the
current NCM link device/inode, literal `readlink` text, resolved `readlink -f`
target, owned function identity and the completed old worker. The new helper
requires the original snapshot digest supplied by the operator. Do not copy a
historical inode into a command without observing that it still matches.

```sh
"$B" sh "$NEW_SCRIPT" recover-check "$FAILED_ATTEMPT" \
  <original-snapshot-sha256> <observed-link-device:inode> \
  '<observed-literal-link-target>'
```

This checks without a ConfigFS mutation. It verifies all ten original sealed
files and the known old helper, unchanged sample and original gadget inventory,
the existing lock owner, `rollback-failed`/`apply-failed` with no challenge or
restore attempt, absence of the old worker PID, absence of guest runners,
the still-bound UDC, owned NCM function, supplied link identity and resolved
target, and the original MAC/interface records. Any live or reused old PID is
refused; the helper never kills it. Read-only diagnostics and evidence files
may be written within the RAM attempt directory.

After that check, request the explicit restoration using the same freshly
observed values:

```sh
"$B" sh "$NEW_SCRIPT" recover-failed "$FAILED_ATTEMPT" \
  <original-snapshot-sha256> <observed-link-device:inode> \
  '<observed-literal-link-target>'
```

The helper exclusively creates `recovery-v1/`, copies and seals the new helper,
the supplied link identity and the old mutable transaction records there, and
starts a detached single-use worker. That worker validates the new seal,
compares the old records again, repeats the full legacy preflight and enters
the existing bounded rollback. It ignores repeated HUP/INT/TERM during the
restore operations. Only verified original ACM-only inventory and UDC binding
allow the existing lock to be released. The original sealed files stay byte
identical; current state and new recovery evidence record the outcome.

Read `recovery-v1/result`, `recovery-v1/worker.log`, `state` and `restored.*`
after serial re-enumeration. `verified-acm-only` plus `rolled-back` is the
helper's verified ConfigFS outcome; independently confirm the recovered ACM
connection and a real host response through the same serial owner. A refused
worker reports `refused-before-mutation`; a failed restore reports
`rollback-failed` and keeps the lock. Neither result authorizes a blind retry.

This legacy recovery path restores ACM only. A later NCM attempt requires a
fresh capture with the new helper after physical ACM recovery is established.

## Offline verification

```sh
sh -n tools/p1/native-usb-ncm.sh
python3 tools/p1/test-native-usb-ncm.py --output /tmp/new-ncm-control-results
```

The output directory must not exist. Tests create ordinary temporary fixture
files and model only ConfigFS operations, while actually running the guard,
detached sessions, PTYs, signals, timeouts, inventory checks and rollback.
They preserve each operation log and refusal/restore result. A named control
can be selected with repeated `--case NAME` options for diagnosis.

The recovery controls include repeated TERM during an in-flight rollback,
changed original inventory before rollback, and a replaced function path.
All three fail against the transferred earlier helper and pass with this
revision. `docs/evidence/p1-native-usb-ncm-20261218/` records the exact source
hashes, results and negative-control evidence. CI executes only these offline
controls, never a physical USB or network action.

The first physical preflight was refused before USB mutation because ConfigFS
recreated attribute inodes between capture and start. All 18 inventoried
attributes kept their exact bytes and device; all nine directories and the ACM
link kept their identity. The corrected inventory compares attributes by
type/path/device/value and keeps directory and link ownership strict. New
controls exercise attribute inode churn before start and rollback, same-value
ACM directory/link replacement at both gates, and attribute symlink refusal.
The physical refusal and revision evidence are recorded in
`docs/evidence/p1-native-usb-ncm-configfs-20261218/`.

Use a new RAM helper path and a fresh capture for this revision. An earlier
attempt's sealed `guard.sh` and inventory remain immutable evidence and cannot
be upgraded in place.

The normalized-link fixtures model the relative target synthesized by Linux
4.9 ConfigFS. Controls cover replacement links before candidate validation
and rollback, exact-old-helper failure followed by sealed recovery, late
worker revalidation, repeated TERM, failed rebind, and refusals for a changed
seal, old helper, original gadget, NCM function/link, lock owner or live
worker/guest. These ordinary-file controls do not emulate the USB controller
or count as a successful physical recovery. Revision evidence is in
`docs/evidence/p1-native-usb-ncm-link-recovery-20261218/`.

## Upstream interfaces

- [Linux USB ConfigFS gadget](https://docs.kernel.org/usb/gadget_configfs.html)
- [Linux 4.9 ConfigFS target-path construction](https://github.com/torvalds/linux/blob/v4.9/fs/configfs/symlink.c)
- [Microsoft supported USB classes](https://learn.microsoft.com/en-us/windows-hardware/drivers/usbcon/supported-usb-classes)
- [Existing project native-network contract](../../docs/P1-ARCHITECTURE-CONTRACT.md)
