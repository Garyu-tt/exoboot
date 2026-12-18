# Native NCM guard recovery qualification

This packet continues the preserved NCM implementation from the previous chat.
It records **offline source and recovery tests**, not USB enumeration, a host
uplink, guest networking, transfer throughput or a new physical launch.

## Source recovery

The transferred helper and 19-control fixture were recovered from
`/workspace/scratch/a6a743c60dfe/exoboot-usb-ncm-p1/tools/p1/`. Their previous
worktree's Git metadata referenced an unavailable older parent repository, so
the files were copied without modifying that snapshot into a fresh worktree
based on published Exoboot commit
`383b570d87ad35225b56b9809fd72fb9a4130d69`.

Original helper SHA256:
`43d32a330436f89ab62519ca57c672f6fd35420580dccb8d7d841999d9b99ff5`.

The independent review found three concrete recovery defects:

1. Cleanup reset INT/TERM handling before rollback. A second TERM could kill
   the shell after UDC detach and before restoring the original ACM binding.
2. Rollback compared the old inventory only after detach/removal. A descriptor
   change by another owner could cause rollback itself to disconnect a working
   ACM candidate before refusing restoration.
3. The ownership check used only `-e`, which misses dangling symlinks. Replacing
   the owned function with such a link could evade verification and leave an
   unowned path while reporting successful rollback.

The focused fix ignores repeated catchable signals during bounded cleanup,
compares the old inventory before detach, and checks both existing and dangling
replacement function paths before mutation. The copied helper's protocol,
capture seal, completion prerequisite, detached worker, ACM-only rollback and
explicit recovered-TTY confirmation remain in use. The operator procedure and
a path-scoped offline CI job are now present.

## Actual validation

All three new fault-injection tests were first run against the original helper.
Each exited 1 at the expected recovery assertion. Their ordinary-file mutation
logs, actual worker process/session records and terminal states are preserved
under `negative/` in the archive; `negative-controls.json` states the observed
failure for each. The earlier helper bytes are retained in each attempt's
`guard.sh`, so these are reproducible negative controls, not source-only claims.

After the fixes, the complete suite ran once on the new base and passed **22 of
22 controls**. This revalidated the transferred 19 controls and the three fixes
together. `sh -n tools/p1/native-usb-ncm.sh` also exited zero. No compiler,
package installation, kernel module, physical ConfigFS mount, USB device,
interface address, route, NAT, disk or boot-slot operation was performed.

The exact passing source hashes are in `offline-result.json`:

| File | SHA256 |
|---|---|
| `tools/p1/native-usb-ncm.sh` | `cac67ac31012bc0c7b82951c6947f1859ea2d7659026c80136bcd4a408a65e5a` |
| `tools/p1/test-native-usb-ncm.py` | `f8122468e7989bebbd648f5476624ac8e97e579cd7db6d1d2653381e16ad05a4` |

The fixture uses real POSIX shell processes, `setsid`, PTYs, HUP/TERM delivery,
timeouts, hashes and file comparisons. A path-constrained Python applet shim
models ConfigFS creation/binding/removal in an ordinary fresh `/tmp` directory.
It does not prove the actual host's kernel behavior or Windows driver binding.
The repeated-signal control really pauses a child while the parent is restoring
UDC, then sends the second TERM to the real worker process.

## Reproduce

```sh
sh -n tools/p1/native-usb-ncm.sh
python3 tools/p1/test-native-usb-ncm.py --output /tmp/new-native-ncm-evidence
```

For a selected fault, add `--case repeated-term-during-rollback`,
`--case changed-inventory-before-rollback` or
`--case replaced-function-before-rollback`. Use a new output directory.
To reproduce a negative control, extract one archived original `guard.sh` and
pass it using `--script`; the corresponding assertion must fail.

`offline-controls.tar.gz` contains every raw passing attempt and the three
negative attempts. `artifact-hashes.json` binds that archive and the two small
receipts. All recorded paths/PIDs are historical fixture identities and must
not be used as live process-control targets.

Physical qualification follows the separate
[operator procedure](../../../tools/p1/native-usb-ncm.md) using the sole current
serial owner after verifying that all runners have stopped. Keep this offline
packet unchanged when appending later hardware observations.
