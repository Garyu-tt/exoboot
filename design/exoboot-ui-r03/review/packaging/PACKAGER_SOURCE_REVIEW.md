# R03 delivery packager — independent source review

**Current disposition: PASS_SOURCE_REVIEW** for corrected packager SHA-256
`8a7ea4d661bad3f5855f2272a99e7266d2fdfb2db225923518aba7538f3c8794`.
The closure below supersedes the initial findings while retaining their history.
Packaging has not been executed by this reviewer.

Initial reviewed source: `design/exoboot-ui-r03/package_delivery.py`, SHA-256
`be428dc5a9795d42eb47c58bdca61f5bb4b36da3aabdcbc5a444f7d5ceb94118`.
Initial disposition: **changes required before packaging**. The root accepted
the two provenance-binding findings and is preparing a correction. The reviewer
did not edit the packager, run it, create release archives, commit, or publish.

## Required provenance corrections

1. **Published commit is not bound to the supplied tree.** The script resolves
   `--tree`, but copies `--commit` into both source maps without resolving it or
   checking `commit^{tree} == tree`. An incorrect commit argument would therefore
   produce a misleading provenance record. Resolve an exact commit and verify
   its tree before reading or writing package output.
2. **Correct binary hashes are not yet bound to the packaged production source.**
   The two hard-coded EXE lengths/hashes match the actual R03 build evidence:
   Companion 1,815,552 bytes / `a5970906c32d54bea02f9023ad9d1034d3aa738e9228ad79d50afa2960740f8e`;
   Connect 1,470,976 bytes / `62380bf3ebe7fb4f4741b85cd971d5c9ea2f17a16622b4f9b8ada2acf1f1f502`.
   However, the initial script accepts any Git tree with those same EXEs. Verify
   the pinned R03 build gates/source freezes and every frozen production blob
   against the supplied tree. Later documentation-only additions must be
   distinguished explicitly rather than silently accepting changed C++/assets.

## Archive construction findings

- `assert len(entries) == len(set(entries))` cannot detect duplicates because
  `entries` is already a dictionary. Earlier insertions can silently overwrite
  a key, particularly when license basenames are flattened. A checked insertion
  helper and preserved relative suffixes avoid that loss. Current distribution
  license files are flat and no actual collision was observed.
- `PurePosixPath` absolute/`..` checks do not reject backslashes or drive-like
  colons, which have different meanings to Windows extractors. Reject those
  separators/forms at the archive admission boundary. No current unsafe tree
  path was identified; this is a correction to the advertised packaging gate.
- Operational integrity checks use Python `assert` and disappear under
  `-O`/`PYTHONOPTIMIZE`. Binary identity, source correspondence, path checks, and
  validation should use explicit failure checks.
- `git archive` may apply export attributes. No `.gitattributes` was found in
  the current source, but comparing the archive inventory and blob hashes to
  `git ls-tree` would make the exact-tree claim verifiable rather than inferred.
- Reopening ZIPs for CRC/count validation is useful. The final validation should
  also match names, payload hashes, explicit file modes, and fixed timestamps
  against the admitted entry map. Required notices should be present before
  either deliverable is written.

## Already-correct scope and clarified privacy boundary

The source is obtained from Git objects rather than a workspace directory scan;
untracked build outputs, dependencies, and private staging files are not
discovered. The Windows executable loop admits exactly the two named, hash-pinned
application EXEs. ZIP ordering, timestamps, Unix regular-file modes, and the
absence of arbitrary executable discovery are explicit. Git source symlinks and
nonregular members are rejected by the initial implementation.

Root clarified that isolated Linux `/srv/mirbi` and ephemeral workspace paths in
raw build evidence are intentional, authorized build provenance. They are not
sensitive Windows profiles, credentials, or unrelated-network inventory. The
initial concern about those Linux paths is **not a blocker**; their original
evidence hashes must be retained. Root will inspect the selected public inventory
for genuinely sensitive or unrelated material. No additional user approval flow
is requested by this review.

The current license directory contains the declared project/third-party notices;
the source package also carries their original source context. The review makes
no new legal interpretation of those licenses. Public host/Web evidence has
already been selected separately; this packager review does not rerun its tests.

Final source reread and disposition will be appended after the root freezes the
corrected packaging code. No packaging execution is authorized or claimed by
this interim report.

## Final source closure

The corrected source was reread without running it. The required provenance
findings are closed, and the inspected archive-admission changes are coherent:

- Full lowercase 40-character Git IDs are required. The resolved supplied
  commit's tree must equal the supplied tree. This binds the source map to that
  local Git object relationship; remote PR/publication identity remains the
  root's separately verified prerequisite.
- The complete recursive `git ls-tree` inventory is compared to the archive's
  exact file set, regular-file modes, and Git blob hashes. Export attributes,
  a missing file, or a substituted payload cannot silently change the claimed
  source tree. Git links, nonregular files, and unsupported modes are rejected.
- The two exact R03 gate hashes are pinned. Their freeze hashes, reviewed-input
  bytes/SHA-256 values, and referenced source-review hashes are checked against
  the admitted Git source. The inspected Connect gate names 22 frozen inputs;
  Companion's freeze names 110. The code performs those checks before writing
  archives; this review does not claim their execution against a not-yet-final
  published commit.
- The two EXE pins remain the actual R03 build identities quoted above. No
  unrelated executable or SDK discovery is performed.
- Every destination is admitted through explicit `require` checks. Duplicate
  insertion, absolute/traversing paths, backslashes, and drive-like colons are
  rejected. License and documentation relative suffixes are preserved instead
  of flattening nested paths to potentially colliding basenames.
- File ordering and ZIP timestamps/modes remain explicit. Archives are reopened
  for CRC and entry-count checks, and final archive sizes/SHA-256 are recorded.
  Windows payload checksums are emitted separately. The implementation refuses
  to overwrite an existing archive at either final path.
- All operational integrity gates now use explicit exceptions rather than
  optimization-removable assertions. Source selection still uses Git objects;
  the two guide files and two hash-pinned EXEs are explicit caller inputs.

The optional stronger per-entry ZIP readback suggested above is not claimed as
implemented; the actual post-write check is CRC plus entry count. Deterministic
ordering/metadata and exact input admission are visible in source. Real archive
contents, final Git publication, output hashes, and delivery results must still
be recorded when root executes the packager with the final tree.

No further blocking issue was found in this scoped reread. The reviewer changed
only this review note, not the packaging code, source index, production files,
build gates, or release outputs. No additional tests or builds were performed.
