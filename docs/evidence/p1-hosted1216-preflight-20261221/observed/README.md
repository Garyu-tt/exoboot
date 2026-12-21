# Integrated ARM64 build and CPU measurements for 1,216 MiB

The [v2 builder](https://github.com/Garyu-tt/exoboot/commit/91996a44c74344623bbd8140a4bd1fb0096dacdb)
with the existing [Hoag virtual output overlay](../../p1-hoag-display-20261221/virtual/)
produced a 668,504-byte ARM64 executable in WSL. Its SHA-256 is
`d225007d927b359b80cabb928cc166e16bfd2a5f1fa36740f4edf3e56e03036d`.
The physical G12 session continued on its previous 1,280 MiB binary.

## Build checks

[The measurements](report.json) cover the 13:35:35 to 13:46:26 UTC
build on 21 December 2026. The reviewed overlay was applied after
extracting the native source archive into a new private directory.
The source manifest and the derived builder have separate identities.
The chosen options were experimental-amd64-v1, dense-two-way, fixed-cache
diagnostics, installed1216 and GPU submission counters.

All 163 commands returned their expected codes. Of these, 115 returned 0,
25 returned 2 and 23 returned 3. The last two groups include intentional
CLI refusals and bounded stops. The 326 saved output streams matched the
command digests. Both normal and optimized runs of the auditor agreed
byte for byte with the builder's report. The 31 archive members matched
the package tree, including link targets. The 25 budget controls agreed
with the 1,280 MiB submission-counter build after accounting for source
and binary identities, paths, the CLI usage selector and elapsed times.

## CPU controls with the original kernel

Two local QEMU Cortex-A57 processes used the original 15,128,968-byte
Ubuntu kernel, the original expanded initrd and the read-only compressed
base. Each had a fresh 128 MiB COW limit, an independent initrd copy
and a distinct output directory. Both stopped at 262,144 instructions
after 32 calls. The CPU controls used no GPU, host input or network.
The disk backend reported zero bytes read and written in both runs.

[The two normalized log digests](cpus.json) match. Each original log
has its own digest. The check verifies the 1,216 MiB layout, replaces
that one line in memory with the known 1,280 MiB layout and normalizes
the five timing fields. The resulting full log has the exact
[previously published digest](../../p1-stock-native18-candidate-20261221/observed/report.json).
No guest file was modified during this comparison.

Run from this directory. LEFT and RIGHT each contain runner.log,
guest.log, status.txt, initrd.expanded and new-stock.cow from the private
controls. Five synthetic tests passed with each Python setting.

```sh
for opt in -B -BO
do
  python3 "$opt" -m unittest -q test_control1216 || exit 1
  python3 "$opt" check_control1216.py "$LEFT" "$RIGHT" | cmp - cpus.json || exit 1
done
```

The output checker is deliberately limited to those five files per run.
It cannot attest how the executable was built or launched. Historical
hashes, the control script and timing alone cannot authorize transfer,
prove a writable desktop boot, or measure hardware 3D.
