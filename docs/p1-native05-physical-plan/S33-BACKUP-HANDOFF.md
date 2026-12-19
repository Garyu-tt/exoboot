# S33 closed-run archive preparation

Status: **prepared offline; no target export, HTTP request, deployment or
deletion performed by this lane**. Root alone operates the Switch. S34's
predecessor placeholders remain unchanged; this backup does not authorize a new
full guest launch or resolve the CPU fault.

Root observed S33 raw status3 and end `2026-12-18T22:41:42Z`, after original
`/init` entry, with a real fault. The archive candidate pins that recorded
outcome, PID20200/start8209942 and boot
`6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6`. It also requires the recorded supervisor,
observer and launcher PIDs to be absent and the final supervisor completion
line to exist, so post-run log writers have closed before sealing.

## Recovered S32 procedure

The exact successful command remains on the laptop at:

`p0/serial-11-ncm-wsl/commands/0071-s32-final-export2.txt`

It is635bytes, SHA256
`17d9ee7c66ed3ae91e24d30e2c3fa805d0e2335aa0b563615b00cac3dfe2a897`.
It used explicit file arguments to `tar -cf -`, piped to gzip. The earlier
0070 command used unsupported `tar -T` and produced an invalid20-byte gzip;
that failed export remains preserved. The successful captured S32 archive is
285,537bytes, SHA256
`6ff8bc2dd6e50e684a4f7e64c94146b5ac22e8801ff99728df23f1b0aaf02eb6`.
The completed S32 extraction/audit was an inline operation, not a retained
standalone helper. Its43-member receipt remains the provenance for that result.

The new S33 exporter keeps the supported explicit-name form. It improves the
status handling by retaining separate tar/gzip results and checking both; CRC,
source hashes and identities must also match before publication. It does not
reuse the invalid `-T` form or infer success from gzip's exit alone.

## Target archive candidate

Source: `tools/p1/export_closed_s33.sh`, SHA256
`5ff3f50a172c6e9c2c4985efae19992b371d537d722f3f4ef7f270bc47f103d5`.

`plan` is read-only. Only an explicit root invocation of `archive` creates:

`/run/p0/p1-stock-amd64v1-s33-01/export-final-02`

It requires that directory to be absent, then retains every attempt artifact.
It archives all regular files below `sample-33` recursively, including
`final-admission`, plus the entire `cow/tmpfs/root.cow`. It preserves the original
sample/COW and excludes the live input FIFO and empty control directories.
It neither modifies nor offloads runtime/input files, starts a server, sends
signals, unmounts a filesystem or changes USB. The root coordinator must keep
these closed source paths exclusively owned for the duration.

All source names must be bounded safe relative paths, with no symlinks or
unexpected hardlinks. The list is limited to256 files, source total160MiB and
COW128MiB. The target requires at least432MiB `MemFree - CmaFree` and zero swap,
covering 128 MiB host reserve, 176 MiB archive/work envelope and the entire
128 MiB COW read-allocation envelope. It does not credit
guest anonymous memory or expected compression. Failure retains the private
export directory and refuses a same-directory retry.

The target emits `S33_ARCHIVE_READY` only after checked source before/after seals,
successful tar/gzip completion and gzip CRC. Final files include:

- `s33-final-02.tar.gz`, plus its `archive.sha256` and `archive.bytes`.
- Exact source filenames, sizes, SHA256 and inode/block identities.
- Before/after source seals and memory snapshots; command return statuses.

Four source receipts are also embedded in the tar. The root should use its
existing owned HTTP/export route and choose an unused port if serving is
needed; no port, listener or serial operation is started by this script.

## Laptop verification after the owner transfers the archive

Source: `tools/p1/verify_closed_s33_archive.py`, SHA256
`7b87aa70155533e2d10c04c527fc52e6e003f58fd16c44325bba6d5acade4154`.

Call it with the local archive, **the independently observed target byte count
and SHA256**, and a fresh destination such as:

`p0/p1-s33-stage-bbd0941-01/s33-final-verified-handoff-01`

The verifier performs no download, network operation or equipment control. It
reads and fsyncs the archive, checks the entire gzip CRC stream and inflation
bound, rejects duplicate/unsafe/link/sparse/unsupported members, and extracts
only ordinary files into a new directory. Each file is streamed, fsynced, closed
and fully re-read with SHA256. No archive permissions or links are restored.
Source archive identity and hash must remain unchanged throughout.

The embedded source lists, sizes and hashes must exactly match the actual tar
members. The recorded raw/end/boot/PID/starttime, completion record, launcher
seal, exact native04 manifest and all five original input hashes are checked.
Only then is `verification.json` written with `verified=true`. Any failure
leaves the partial attempt and emits no accepted receipt. Directory/power-loss
durability is not claimed by file fsync.

Root may consider a later COW offload only after both the transferred compressed
archive and fully extracted/read-back COW are verified and the full receipt is
retained. This preparation itself performs no offload and makes no KDE or
graphics acceptance claim.

## Offline controls

`tests/closed_s33_archive.py` passes 20 offline controls: successful full
extraction/readback, wrong outcome/start/input/source seals, missing/duplicate
members, symlink/hardlink/traversal/absolute paths, CRC corruption, wrong archive
size/hash and reused output. The tiny synthetic manifest digest is substituted
only inside the test; the immutable real default pin is separately checked
against S33's launcher. Source/test hashes and cases are retained in
`s33-backup-offline-tests.json`. Only target `plan` was executed locally; no
target archive operation or real S33 archive has been qualified yet.

The root review caught a literal `+` appended to the tar status filename in the
first prepared version, before any deployment. The corrected writer is exercised
with a real temporary tar/gzip pipeline: successful exact status filename and
member inventory, independent tar failure, and independent gzip failure. The
original 17 reader/plan controls did not cover that writer path. The fixed
exporter remains unexecuted on equipment.


## Owner-observed first export and exact recovery

Root ran the corrected first exporter once as command0090. Tar, gzip and CRC
passed, then the strict source identity comparison refused. Command0091 found
all source before/after SHA256 values identical. The only identity difference
was COW `st_blocks`:400 to262040 (204800 to134164480 allocated bytes).
Device21, inode54864, logical size134164480, mtime/ctime1797629285 and nlink1
were unchanged. All four recorded PIDs were absent and S33's completed outcome
was unchanged.

Reading the sparse tmpfs COW materialized its pages. This is a measured storage
allocation change, not a guest restart or a data change. Root preserves the
entire failed `export-final-01` directory and partial archive with both seals.
The owner observed actual free memory above 2 GiB, so that attempt
remained within available memory; its304MiB constant nevertheless omitted the
possible128MiB COW read allocation.

The explicit recovery changes only the new export/archive prefix to02, the
verifier's matching META02 paths, and the conservative guard to432MiB. All
hash, inode/block/time/link-count equality checks remain strict. No exception
for changed allocation is added, and no archive01 result is relabelled accepted.
The same20 local controls pass against these exact02 sources. Root alone may
stage the fresh script and perform the single proposed02 export.
