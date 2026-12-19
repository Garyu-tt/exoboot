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
  --ref EXOBOOT_COMMIT \
  --expected-tree EXOBOOT_TREE \
  --output /fresh/native-source.tgz
```

Use the full commit and its separately verified tree, not a moving branch name.
The export records the resolved commit identity. If the same tree is published
under another commit, its seven payloads remain identical but the manifest and
archive digest change; regenerate and pin that export explicitly. See
`docs/native-presenter-integration/HANDOFF.md` for the current integration.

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
with the requested Git tree. Each selected export needs both checks for all seven
files.

Keep `native_source_archive.py` next to the builder when staging it. Both files
are included in a packaged runtime and covered by its manifest and checksum
list. `native-source-selection.json`, the runtime manifest and the bundle
receipt record the selected archive digest and its native commit/tree. The
Skrillex commit/tree and builder bytes have their own identities; the native
archive is not a claim about unrelated files in an Exoboot checkout.

## Controls

The portable test uses the preserved real legacy archive, the selected immutable
export, independently malformed archives and a separate temporary Git repo:

```sh
python3 -B tests/native_source_archive.py \
  --legacy-archive /preserved/legacy-native-source.tgz \
  --candidate-archive /fresh/native-source.tgz \
  --artifacts /fresh/native-source-controls
```

It covers the default archive, explicit selection, malformed inventory and
hashes, compressed and expanded bounds, paired CLI refusal, and deterministic
export from immutable Git objects despite a dirty checkout. Binary fixture
bytes include CR and NUL, so newline normalization is observable. The test emits
a receipt for its 34 controls. The full runtime build then rebuilds
all native consumers against the selected presenter/header; CPU and CLI
qualification do not establish physical NVIDIA presentation of these new
logs.

Source selection is independent of `--cpu-profile` and `--native-cache`. Their
defaults remain `conservative` and `direct`; selecting a different native archive
does not enable the experimental ISA profile or the two-way cache. Their existing
build flags, named CPU/cache gates and receipt fields remain in the builder.
