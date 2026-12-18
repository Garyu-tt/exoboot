# Immutable native sources for the integrated ARM64 runtime

`build_integrated_native_runtime_v2.py` keeps its original sealed native source
archive by default. Editing the tracked presenter alone does not change that
default. A later source selection is explicit and requires both options:

```sh
python3 -B tools/p1/build_integrated_native_runtime_v2.py \
  --source /fresh/skrillex-source --commit SKRILLEX_COMMIT --tree SKRILLEX_TREE \
  --source-bundle /fresh/source.bundle --source-bundle-sha256 BUNDLE_SHA256 \
  --native-source-archive /fresh/native-source.tgz \
  --native-source-sha256 NATIVE_ARCHIVE_SHA256 \
  --output-dir /fresh/runtime-build --package
```

The paired options are checked before output creation or dependency access.
The digest must contain 64 lowercase hexadecimal characters. Omitting both
continues to select the original archive with SHA256
`670a78a4eb07ffb3c861e49c3364bff4a3752eeaa5f5c99e0f426efdabed9b19`.
An explicit archive must use the new immutable-export manifest; the legacy
manifest is accepted only through the preserved default path.

## Export from one exact Git tree

Run the exporter with an immutable commit and its separately checked tree:

```sh
python3 -B tools/p1/export_integrated_native_sources.py \
  --exoboot /path/to/exoboot \
  --ref e7a5e13b837786bcb0367b7455aad346ea7a8446 \
  --expected-tree 40b63e449af5b82355b9acc52681a5f860f4c268 \
  --output /fresh/native-source.tgz
```

This example is the local merge corresponding to published feature commit
`93695e19edc126153e336f0511d88a1563de6696`, with the same exact tree. A clone
that only has the published history can use that published commit and the
same expected tree. Its seven payloads are identical; its manifest records
the different commit identity, so the resulting archive has a different
digest and must be explicitly pinned after verification.

The exporter reads every source through `git ls-tree` and `git cat-file blob`.
It requires mode `100644`, verifies the Git blob hash of the raw bytes, and
never reads the checkout's source files. Dirty, deleted or untracked working
files therefore cannot leak into the export. Every included file has a Git
path, blob SHA, length and SHA256 in `source-manifest.json`:

- `native-output-device.c` and `.h`;
- `native-virgl-presenter.c` and `.h`;
- `native-presenter-geometry.c` and `.h`;
- `replay-native-output.c`.

The export is a deterministic USTAR archive compressed with a zero timestamp.
Output creation is exclusive. No old archive contents are used as inputs.
The round-trip validator compares the complete payload and manifest before
the exporter writes the archive.

## Bounded validation and provenance

`native_source_archive.py` accepts at most 1 MiB compressed and at most 1 MiB
after gzip expansion. It requires the complete flat inventory, regular files
only, no duplicate members or JSON object keys, valid commit/tree identities,
and matching lengths, SHA256 and Git blob hashes. It refuses absolute paths,
traversal, symbolic links, hard links and extra files. The whole archive is
validated before the native-source output directory is created.

The pinned archive digest binds these selected bytes. A JSON manifest alone
does not prove that a claimed commit belongs to an external Git repository:
that link is supplied by the immutable exporter and an independent comparison
with the requested Git tree. The v4 evidence records both checks for all seven
files.

Keep `native_source_archive.py` next to the builder when staging it. Both files
are included in a packaged runtime and covered by its manifest and checksum
list. `native-source-selection.json`, the runtime manifest and the bundle
receipt record the selected archive digest and its native commit/tree. The
Skrillex commit/tree and builder bytes have their own identities; the native
archive is not a claim about unrelated files in an Exoboot checkout.

## Controls

The portable test uses the preserved real legacy archive, the immutable v4
export, independently malformed archives and a separate temporary Git repo:

```sh
python3 -B tests/native_source_archive.py \
  --legacy-archive docs/evidence/p1-native-presenter-runtime-v4-20261218/legacy-native-source.tgz \
  --candidate-archive docs/evidence/p1-native-presenter-runtime-v4-20261218/native-source.tgz \
  --artifacts /fresh/native-source-controls
```

It covers the default archive, explicit selection, malformed inventory and
hashes, compressed and expanded bounds, paired CLI refusal, and deterministic
export from immutable Git objects despite a dirty checkout. Binary fixture
bytes include CR and NUL, so newline normalization is observable. All 34
controls pass in the recorded packet. The full runtime build then rebuilds
all native consumers against the selected presenter/header; CPU and CLI
qualification do not establish physical NVIDIA presentation of these new
logs.
