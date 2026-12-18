# ConfigFS attribute identity correction

This revision follows the first physical start refusal of the NCM guard. It
does not claim NCM enumeration, a host uplink, guest networking or throughput.
The physical operator remains the sole owner of USB/ACM actions.

## Observed failure

The preserved serial excerpt in `physical-refusal.txt` shows `start` returning
2 with `changed_snapshot_or_sample`. All ten sealed snapshot files passed
their checks. The before/after inventory diff contains 28 rows: nine directories,
one ACM link and 18 attributes. Every attribute kept the same device and exact
byte value but changed inode. Every directory and the ACM link kept the same
device/inode; the link also retained its literal target. UDC still read
`700d0000.xudc`. The refusal occurred before the detached worker and before
any USB mutation. The separately checked UDC is a nineteenth attribute and is
intentionally excluded from this inventory.

`physical-inventory-analysis.json` records the parsed exact changes and the raw
excerpt hash. For example, `bDeviceClass` changed `15:19102` to `15:19357` with
identical bytes `307865660a`; ACM `port_num` changed `15:18261` to `15:21559`
with identical bytes `300a`. This was a false rejection of unchanged objects,
not evidence that another process replaced the gadget.

## Minimal fix and ownership boundary

The production delta changes only the attribute inventory's `stat` format from
`%d:%i` to `%d`. The declared attribute path, regular-file/non-symlink check,
device and exact bytes remain checked. Directory and ACM-link device/inode,
the link's literal/resolved target, the 28-node inventory, descriptor values,
boot/process identity, seals and rollback checks remain strict.

This matches the upstream ConfigFS implementation: ordinary and binary
attributes are unpinned, lookup attaches an attribute through inode creation,
and inode creation obtains a new inode number. Directory/link dentries are
pinned. See the upstream Linux v4.9
[type flags](https://github.com/torvalds/linux/blob/v4.9/fs/configfs/configfs_internal.h),
[attribute lookup](https://github.com/torvalds/linux/blob/v4.9/fs/configfs/dir.c)
and [inode creation](https://github.com/torvalds/linux/blob/v4.9/fs/configfs/inode.c).
`primary-sources.json` records their blob SHAs. These sources corroborate the
observed behavior; they do not identify the exact running vendor kernel binary.

## Validation

The previous helper (`cac67ac31012bc0c7b82951c6947f1859ea2d7659026c80136bcd4a408a65e5a`)
fails the new unchanged-attribute churn control with the same refusal and zero
modeled USB mutations. The corrected helper passes all **28 offline controls**,
including the previous 22 and these six additions:

1. Replace all 18 attribute inodes while preserving type, device and exact
   bytes, both before start and before rollback; apply and exact rollback pass.
2. Replace the ACM directory with an equivalent fresh directory before start;
   start refuses before mutation.
3. Replace that directory before rollback; rollback refuses before detach and
   retains the ownership lock.
4. Replace the ACM symlink with a fresh link with the same target before start;
   start refuses before mutation.
5. Replace the same-target link before rollback; rollback refuses before detach
   and retains the ownership lock.
6. Replace an attribute with a symlink exposing identical bytes; start refuses.

The old fixture objects remain allocated when replaced, ensuring real inode
changes instead of relying on allocator reuse. All existing descriptor-value,
unknown-node, signal, detach/rebind-failure, confirmation and rollback controls
still pass. Shell syntax and `git diff --check` also pass. The full suite was
rerun because the corrected inventory is used by capture, start, candidate
validation and every rollback gate.

| Source | SHA256 |
| --- | --- |
| `tools/p1/native-usb-ncm.sh` | `c92702945feedde7967b80dd49d3fa28c97e716848afe980689df0b71ac49a36` |
| `tools/p1/test-native-usb-ncm.py` | `bf2a1c9a12c5cddaabf0334cd81f9e765deaf9549f9a48bcc13977db04455259` |

`offline-result.json` identifies all 28 passing controls. The archive preserves
their real shell/PTY/process evidence, ordinary-file fixture mutations, the
failed previous-helper attempt, run logs and exact helper copies. This fixture
models ConfigFS operations; it does not exercise a physical controller or the
Windows NCM driver. `artifact-hashes.json` binds the evidence files.

## Reproduce and qualify

```sh
sh -n tools/p1/native-usb-ncm.sh
python3 tools/p1/test-native-usb-ncm.py --output /tmp/new-ncm-configfs-evidence
```

Select the new positive case with `--case attribute-inode-churn-start-and-rollback`.
To reproduce the negative control, extract `previous-helper.sh` from the archive
and pass it with `--script`; that positive assertion must fail before mutation.

The operator must transfer the revised helper to a **new RAM path** and make a
fresh capture. Do not replace an old sealed helper or reuse its inventory. The
earlier attempt remains evidence. Physical qualification continues under the
[operator procedure](../../../tools/p1/native-usb-ncm.md) with the same bounded
rollback and recovered-ACM confirmation requirements.
