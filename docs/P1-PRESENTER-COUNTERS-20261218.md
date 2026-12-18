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
These are component compilations: no full runtime was relinked and no GPU or
Switch operation was performed. WSL's Windows-mounted fresh source copy
reported executable file modes during `git apply`; the patch applied with
exit 0 and the resulting source/header hashes matched before compilation.

## Next handoff

The diagnostic correction and component qualification are complete. Before
using it in a later native runtime, export the new immutable native sources,
explicitly qualify their new archive pin and rebuild all users of the
appended `P1NativePresenter` fields. The current integrated builder deliberately
uses the old sealed source archive; merely changing tracked C files does not
replace a running or subsequently pinned runtime.

Physical NVIDIA qualification of these new logs remains pending. Preserve
S31 and its old counters as its own evidence. The broader pending task is
unchanged stock Linux desktop composition and actual guest resource frames,
followed by KDE and hardware acceleration acceptance.
