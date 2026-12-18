# Native presenter: distinguish resource, cursor and clear presentations

## Observed defect and source provenance

The original presenter increments `frames` after every successful native swap
and producer/consumer confirmation. Portable GPU cleanup calls the presenter's
reset callback, which discards scanout/cursor storage and presents an opaque
black buffer. Consequently a run with **zero guest GPU commands** can finish
with `frames=1`, `producer=1`, `consumer=1`, and `resource=0`. That total proves
the native output path ran; it does not prove a guest resource was presented.

The maintained implementation is `tools/p1/native-virgl-presenter.c`, published
in the recovered history by `993a88d`. Its original SHA256 is
`1698acfbfd0938e9bff436190dba264a8e22e71f6e953bee09ebb3275216b1f0`.
That exact file and its original header match the native-source entries in
the qualified v3 manifest, SHA256
`e57614660f7a26f4e74c00a8002a6e10abd5d6c2bac56724497bdf401a48d6cb`.
The manifest retains the older source-export provenance
`9d8d0e68abaf08244226405255348e5a50bc61e0`, tree
`163d6334d873bf8e6cbb8df654fa789c911b608c`; byte/blob identity, rather than a
guess about the reconstructed Git history, establishes the correspondence.
See [provenance.json](evidence/p1-native-presenter-counters-20261218/provenance.json).

This correction was developed separately from the running S31, based on
Exoboot `4c99fd21ca356a40485fff0207adf904e5f227c1`. The delivered S31 binary,
launcher, native-source archive and builder pins remain unchanged.

## Counter contract

Existing `frames`, `producer_frame`, `consumer_frame`, and their log fields
retain their previous meaning. Three appended counters partition successful
presentations by the callback that requested them:

| Counter / `kind` | `cause` | Meaning |
| --- | --- | --- |
| `resource_frames` / `resource` | `scanout`, `flush` | A validated nonzero resource was set as scanout or its flush was presented. |
| `cursor_frames` / `cursor` | `cursor` | A cursor update, move or hide recomposed the existing scanout. |
| `clear_frames` / `clear` | `disable`, `reset` | Scanout was disabled or the device reset/closed; the sink presented a clear buffer. |

For successful classified presentations:

```text
frames = resource_frames + cursor_frames + clear_frames
```

The counters change only after composition/fence, swap and advancing producer
plus completed consumer checks succeed. Failed swaps or consumer queries do
not publish a success count. A cursor update without an active scanout does
not present a buffer and changes no counter. Invalid callback inputs change
no counter. Close retains the totals and appends them after its existing
`frames` and `success` fields.

The zero-command cleanup now records:

```text
native-presenter frame=1 producer=1 consumer=1 resource=0 cursor=0 readback=1 kind=clear cause=reset resource_frames=0 cursor_frames=0 clear_frames=1
native-presenter close frames=1 success=1 resource_frames=0 cursor_frames=0 clear_frames=1
```

Here `readback=1` belongs to the explicit software qualification fixture.
Production readback remains disabled unless the existing qualification API
is explicitly enabled. The native NVIDIA selection, EGLImage import,
composition, fences, wait bounds and output device are unchanged.

`resource_frames > 0` establishes a completed presentation callback for a
resource. It does **not** establish changed pixel contents, guest shader
execution, a visible desktop, optical correctness or KDE. Guest command and
resource evidence must still be correlated with the relevant frame logs.
The host qualification probe can also create resources, so these counters
are intentionally named `resource_frames`, not `guest_rendered_frames`.

## Reproducible qualification

`tests/native_presenter_counters.c` includes the actual production presenter
and links the real portable `skr_virtio_gpu_cleanup`. A Mesa pbuffer replaces
the native device; a small deterministic function replaces only EGLStream
producer/consumer counters. CPU texture uploads seed test resources only.
The production native-open function is never used to enable a software path.

The same test is compiled against the original and corrected source:

- **Before:** the original C/header reproduce one opaque black cleanup frame
  with zero guest commands. The regression aborts specifically because the
  new clear classification is absent; the complete old log is preserved.
- **After:** zero-command cleanup reports resource 0, cursor 0, clear 1.
- **Callback sequence:** scanout and flush, cursor show and hide, disable and
  reset produce six total frames, partitioned 2 resource / 2 cursor / 2 clear.
  Cursor callbacks without scanout and invalid callbacks add no frames.
- **Failure controls:** injected swap and consumer-query failures produce
  zero total and category counts, with `success=0` at close.
- **ASan/UBSan:** the same corrected controls pass. Leak detection is disabled;
  this packet makes no LeakSanitizer claim about Mesa or its driver lifetime.

The [result receipt](evidence/p1-native-presenter-counters-20261218/result.json)
and [commands](evidence/p1-native-presenter-counters-20261218/commands.json)
preserve all seven compile/run commands and fourteen stdout/stderr hashes.
[Independent review](evidence/p1-native-presenter-counters-20261218/independent-REVIEW.md)
checked the production semantics, test source and raw evidence without
rerunning or modifying the author's tests. No blocking findings remain.

Reproduce with existing Mesa/libepoxy runtime libraries and explicit header
roots; no package installation is performed by the runner:

```sh
python3 -B tests/native_presenter_counters.py \
  --skrillex /path/to/skrillex \
  --epoxy-include /path/to/epoxy/include \
  --egl-include /path/to/egl/include \
  --virgl-include /path/to/virglrenderer/src \
  --output /fresh/output-directory \
  --baseline-ref 4c99fd21ca356a40485fff0207adf904e5f227c1 \
  --sanitizers
```

Two fresh production objects, the presenter and `replay-native-output`, also
compile with the exact existing v3 AArch64 compiler, flags and dependency
closure. The old v3 native-source bytes remain verified and unchanged. The
[AArch64 receipt](evidence/p1-native-presenter-counters-20261218/aarch64-compile.json)
is SHA256 `491488a301252984b93f1bf9a884e0f31e310e71049bbea623cb5c9678b82150`.
That initial packet covers component compilations; it did not relink the full
runtime or perform a GPU/Switch operation. WSL's Windows-mounted fresh source copy
reported executable file modes during `git apply`; the patch applied with
exit 0 and the resulting source/header hashes matched before compilation.

## Explicit export and complete v4 rebuild

The follow-up exports **all seven native source files** from local merged
Exoboot commit `e7a5e13b837786bcb0367b7455aad346ea7a8446`, tree
`40b63e449af5b82355b9acc52681a5f860f4c268`. Published feature commit
`93695e19edc126153e336f0511d88a1563de6696` has that same tree. Every input was
read through Git objects and checked against its exact blob; no old archive
payload or working-tree source was substituted. The
[export manifest](evidence/p1-native-presenter-runtime-v4-20261218/native-source-export.json)
records length, SHA256, Git blob and Git path for every file. An independent
review repeated all seven comparisons against the frozen tree.

The builder now accepts paired `--native-source-archive` and
`--native-source-sha256` options. Both must be supplied together. The former
default archive and pin remain unchanged when neither option is supplied.
The [source archive contract](../tools/p1/native-source-archive.md) documents
the bounded validator, immutable exporter and explicit selection. All 34
controls pass, including the actual legacy archive, malformed archive and
manifest refusals, paired CLI refusal, and deterministic Git export with
dirty checkout files and binary CR/NUL fixture bytes.

The full NVIDIA presenter runtime was rebuilt in the fresh staging directory
`p1-integrated-runtime-proshka-20261218-v4/build-v1` with the unchanged
Skrillex freeze `f393c2468a791dbaf3c8d740eebcc2539623e246`, tree
`a3a37993b2203f63f440b75341591e6fed73adf5`. All native runtime consumers were compiled
against the new presenter/header and linked into the final runtime. The
existing compiler/dependency seals, direct cache geometry and single-vCPU
execution remain the selected configuration.

The bounded build ran on 18 December 2026 from **16:26:18.365 to
16:29:24.863 UTC**, completed with exit 0 in **186.494486564 seconds**, and
passed all **69 command gates**. These include the fresh AArch64 CPU/MMU,
disabled-CET RDSSP, input/GPU/net, prefix/A-bit-alias, loader/seed/statistics,
fingerprint and compressed-block controls; the independent malformed/I/O
fixtures; and synthetic native CLI checks. The production compressed reader
again verified all 3 GiB of original guest bytes against SHA256
`32cf6249beec88a14072c836c8da97bfd145e6f7ecbd71a21310e3988010b202`.
Expected refusal and halt exit codes are recorded separately from failures.

| v4 artifact | Bytes | SHA256 |
| --- | ---: | --- |
| Explicit native-source archive | 9,921 | `3f1f7c7be93e6b8184e54e07655869568c89de43a0a239cb29a64b5749243a97` |
| Full ARM64 addon | 4,426,173 | `669e55ad6aa478813fd8f5a193d55989389d4e302444750b97d144f5096cdb46` |
| `bin/linux_direct16` | 523,488 | `c8ecd6e95fe585739d89d53c323d72c1d34e430887064899f9a119706c5d29af` |
| `MANIFEST.json` | 146,390 | `95b79cef071417999beb2225bd1c8ee62ca75b1d2ca24f9128e54b2347d4381c` |
| `SHA256SUMS` | 2,129 | `8867357830c63e31d62799990731a84260a1312076e79fb7d7030e90c92872ee` |

The [v4 packet](evidence/p1-native-presenter-runtime-v4-20261218/README.md)
preserves 165 byte-verified raw records and the exact source archive.
Every member of the completed addon was compared with the runtime files:
25 regular files totaling 6,526,181 bytes and four relative library symlinks.
The v3 donor Git source, bundle, binary, manifest and addon were checked
unchanged before and after the build. A preparation-script text transfer was
refused by its SHA guard after Windows changed LF to CRLF; the received file
was preserved, and raw base64 transfer restored the exact original bytes
before execution. No production source or receipt was normalized.

## Next handoff

The new source pin and complete ARM64 runtime are ready for a later bounded
physical qualification. **The new presenter logs have not been qualified on
the physical NVIDIA output.** The current S31 continues to use its original
v3 runtime and original counters; its binary, launcher and transport were
not changed by this work. Do not treat the hosted component/full-build
results as a physical presentation result.

The broader pending task remains stock Linux desktop composition and actual
guest resource frames, followed by KDE and hardware acceleration acceptance.
