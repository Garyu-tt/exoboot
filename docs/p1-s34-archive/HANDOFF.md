# S34 closure archive: recovered tools and bounded offline qualification

These tools prepare a final S34 archive after the physical owner observes
natural closure. They do not stop a process, serve a directory, delete a
source, unmount the COW, or start another guest. No target command ran in this
recovery lane. The actual S34 outcome is not inferred from the synthetic tests.

## Recovered source

The isolated branch starts at Exoboot `5f3111e2f41a838f9b892a05a47eae80589bf6d9`.
Both previously untracked files were copied byte for byte from
`/workspace/scratch/36b210e80f6e/exoboot/tools/p1/` before review. The originals
remain unchanged, including their modification times.

| Inherited file | Bytes | SHA256 |
| --- | ---: | --- |
| `export_closed_s34.sh` | 5658 | `b14d7da492d2cf337ce99d06e0f2ca6532becdd365d06cb1daff7a9a0093c361` |
| `verify_closed_s34_archive.py` | 8575 | `85f97078a7fe71168f3142093f2ef59fa627b3571301910c30fb595e887e1210` |

## Review and corrections

The exporter already binds the host boot, start UTC, runner PID 31202 and
starttime 8978916. It requires caller-supplied raw status and end UTC to match
the observed records, a completion record/marker, and absence of the runner,
supervisor, memory observer and launcher PIDs. It refuses reused output,
symlinks, hardlinked files, unsafe names, oversized input, and insufficient
non-CMA free memory. Its 432 MiB admission accounts for reading the sparse COW
and writing the archive. Source contents and identities are compared again
after compression; allocation counts are recorded separately because reading
sparse tmpfs can materialize zero pages.

Two narrow omissions were reproduced before correction:

- The closure helper accepted a `runner-start.stat` whose first PID differed,
  or whose path was a symlink. It now requires the same regular-file checks
  as other records and checks the stat PID as well as its starttime. Later
  inventory/verifier checks already rejected those cases; the correction
  prevents the exporter from beginning under that inconsistent identity.
- The verifier included `source.identity` and `source.allocation` in its
  archive inventory but did not parse them. It accepted empty receipts, a
  wrong identity size, a link count of two, and a negative allocation. It
  now requires complete, duplicate-free inventories, the six-field physical
  identity format, matching sizes, link count one and nonnegative block
  counts. This validates receipt consistency; it does not claim the local
  extractor independently observed the device inode or allocation.

The original COW size cap (128 MiB), input cap (160 MiB), archive/inflation
bounds, exact native06 launcher/manifest/input seals and archive location are
unchanged. Only the owner may supply the actual closure outcome and run the
exporter. A refusal leaves the failed output available for inspection; it is
not permission to delete or reuse that directory automatically.

## Executed checks

`python3 tests/closed_s34_archive.py` runs 38 bounded offline controls in less
than two seconds on this host. `inherited-controls.json` records the initial
31 passing and seven failing controls; `offline-controls.json` records all
38 passing with the identical test source. The checks include the real shell
`plan` mode and extracted closure helper, all four live-owner refusals, and
the actual tar/gzip pipeline fragment under isolated fixtures, with injected
tar and gzip failures. No full `archive` mode runs.

The verifier controls use tiny synthetic tarballs and cover exact extraction,
COW readback, source hashes/sizes/metadata, changed outcome/input pins, missing
or duplicate members, symlinks/hardlinks, traversal, CRC errors, wrong archive
size/hash, and an existing output directory. The real launcher hash and all
five original input hashes are checked against the repository launcher. Only
the imported test module's manifest hash is temporarily replaced by a tiny
fixture hash; the production native06 manifest pin is independently checked
first and never modified. The fixture end UTC is explicitly synthetic.

Shell syntax and Python syntax pass. Final corrected tool hashes and the test
hash are recorded in `offline-controls.json`. This is tool qualification, not
a physical export, guest execution, boot progress, or KDE result.

## Owner continuation

Inspect closure and all owner PIDs before calling the exporter with
`archive RAW END_UTC`; `plan` is read-only and needs no target tools. Wait for
`S34_ARCHIVE_READY`, then preserve the printed archive size and SHA256 through
the owner's existing transfer channel. On a local computer, invoke
`verify_closed_s34_archive.py --archive PATH --bytes OBSERVED_BYTES --sha256
OBSERVED_SHA256 --output NEW_DIRECTORY --raw-status RAW --end-utc END_UTC`.
The verifier never contacts equipment and creates its output exclusively.
Keep the archive and original COW until the owner has reviewed the complete
verification receipt. Cleanup or a successor launch remains a separate action.
