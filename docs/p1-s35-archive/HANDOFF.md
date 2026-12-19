# Prepared S35 closure export; closure is not observed here

This preparation starts at Exoboot `6e80f9a24184393bf3df810d493c8bcc596e2323`
in an isolated clone. The live S35 remains under root's control. No equipment,
laptop, live archive, process signal or remote publication is used in this work.
The S34 exporter and its evidence are unchanged.

## Identity and outcome

`tools/p1/export_closed_s35.sh` binds the observed S35 identity supplied by root:

- Sample: `/run/p0/p1-stock-amd64v1-s35-01/sample-35`.
- Boot: `6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6`.
- Runner: PID `24167`, start ticks `14055166`.
- Start UTC: `2026-12-19T13:42:15Z`.

**Raw status and end UTC remain unknown.** The exporter has empty outcome
constants and accepts them only as explicit `archive RAW END_UTC` arguments.
Root must first observe the actual completed records. Plan mode has no target
access and cannot imply that the sample has ended.

## Guards and preserved archival behavior

Before any export directory is created, the script requires exact sample and
host identity, supplied outcome matching the actual records, absence of all
four recorded owners, the byte-exact S35 completion JSON and matching supervisor
completion marker. Native09 source is bound by the current runtime hash, copied
launcher/hash record, copied manifest/hash/source/tree, and all five complete
final-input hashes written by the launcher. The original 682 MiB compressed
Ubuntu base is not reread by this additional predicate.

The still-mounted COW must match its recorded mount device/inode and remain a
private 128 MiB tmpfs with `rw,nosuid,nodev,noexec`. Its existing file bound,
content hashes and source identities are checked by the inherited archive
pipeline. Source provenance, COW identity and closure are rechecked before the
pipeline and after compression.

The complete archive-writing tail is unchanged from the reviewed S34 exporter
apart from sample/output names and one refusal label. It keeps the 432 MiB
non-CMA free-memory floor, no-swap rule, 128 MiB COW cap, 160 MiB total source
cap, 40–256-file inventory, exclusive output directory, checked tar/gzip statuses,
CRC verification and before/after source seals. Sparse tmpfs allocation counts
remain separately recorded because reading holes can materialize zero pages.

It writes only a new `/run/p0/p1-stock-amd64v1-s35-01/export-final-01/` and, on
success, emits `S35_ARCHIVE_READY` with the archive's SHA256 and byte count.
The complete sample and COW remain in place. No server is opened; no input,
runtime or source file is removed or changed, and no filesystem is unmounted.
Any refused/uncertain export must be inspected; the script does not delete or
reuse its output directory.

## Offline checks

`python3 -B tests/closed_s35_export.py` passes 26 focused controls. They check
plan/unknown outcomes, actual native09 launcher pins, exact preservation of the
reviewed archive tail, and isolated closure/source/COW predicates. Cases include
all four live-owner refusals, missing or contradictory outcome records, changed
PID/starttime/boot, modified runtime/manifest/launcher/final-input records and
wrong COW mount identity/options. Only the two small fixture artifact hashes are
substituted inside fixture environments; production pins are checked separately
against the actual repository launcher. The test never executes full `archive`
mode or a target command.

The prepared outcome is a reviewed export tool, not a final S35 archive or a
closure observation. Root owns any later execution, transfer and independent
verification of the resulting sample/COW bytes. The existing S34 archive
verifier is identity-specific and remains unchanged.

## Local S35 archive verifier

`tools/p1/verify_closed_s35_archive.py` now provides the corresponding local
verifier. Supply the actual archive size and SHA256 observed after
`S35_ARCHIVE_READY`, plus actual raw status and end UTC. No outcome defaults
are provided; the destination must be new.

```sh
python3 -I -B verify_closed_s35_archive.py \
  --archive /absolute/s35-final-01.tar.gz \
  --bytes OBSERVED_ARCHIVE_BYTES --sha256 OBSERVED_ARCHIVE_SHA256 \
  --output /absolute/new-s35-verified-directory \
  --raw-status OBSERVED_RAW_STATUS --end-utc OBSERVED_END_UTC
```

The bounded extractor is reused byte-for-byte from S34; its path grammar only
changes the accepted sample prefix. It checks caller-supplied archive seals,
gzip CRC, canonical paths, ordinary file types, duplicate members, source
inventories and all extracted file readbacks. Symlinks, hardlinks, traversal,
absolute paths, sparse/PAX forms and an existing output are refused. Original
bounds remain 176 MiB compressed, 162 MiB inflated, 161 MiB member data and
261 members; S35 validation also enforces the 160 MiB source and 128 MiB COW
content/allocation bounds. Files are fsynced; directory durability after sudden
power loss is not claimed. The source archive remains unchanged.

S35-specific validation binds actual PID/starttime/boot/start UTC, exact
completion JSON and native09 manifest/source/tree/launcher/build contract/five
final-input records. All four owner PID records must exist. Runner stat is
bound to the actual runner; supervisor stat/tail must agree on starttime and
detached session. Recorded COW device/inode and mounted/start/end mount
snapshots must be consistent with the protected writable tmpfs.

The local verifier establishes archived-record consistency. It cannot observe
current physical `/proc`; the exporter performs the owner-absence guard.
The receipt explicitly reports `live_owner_absence_independently_verified:false`
separately from owner-record and COW-mount-record consistency. It never infers
KDE or guest acceptance from successful extraction.

`tests/closed_s35_archive.py` passes 47 focused checks using tiny synthetic
archives, including source/owner/COW mismatches, unsafe tar paths/types,
duplicate/inconsistent receipts, CRC/seal failures and existing-output refusal.
The production manifest pin is bound to the real launcher/exporter before
substituting a tiny manifest hash only inside the imported test instance.
Source pins remain unchanged. Independent source review found no blocker in
the exact verifier, producer contracts or reused extractor. No real S35
closure, archive, network or equipment execution was observed or performed.
