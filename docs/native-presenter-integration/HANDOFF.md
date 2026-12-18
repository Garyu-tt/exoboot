# Native presenter integration — 2026-12-18

## Scope and source reuse

Base: Exoboot `8b49ab8fbf1835c2bdebff88053db10213fb61ee`, tree
`2de8415ba94bda3d96bc92f57940030ad6212b8d`.

The presenter/header and counter controls are reused byte for byte from local
`d78a74f9d17487c55dd394a402e09923aa3fe625` in the preserved PR #291 worktree.
This integration adds no second set of counters. Successful presentations are
partitioned into resource, cursor and clear causes after swap/consumer success;
failed swaps or consumer queries do not increment the counters. Resource frames
alone do not prove guest rendering, KDE or physical panel output.

## Fresh local check

`tests/native_presenter_counters.py` passed seven compiler/control invocations:
the old source reproduced the missing classification, and current production
callbacks passed optimized and ASan/UBSan controls using a Mesa llvmpipe pbuffer.
The fixture checks no-guest cleanup, scanout/flush, cursor/disable/reset, invalid
callbacks, failed swap and failed consumer query. Native output open is forbidden
in the fixture. The device and EGLStream counter are test doubles.

Full local logs are in
`/workspace/scratch/bbd0941aa1fa/native-presenter-integration-validation/counters`.
The result records exact source seals, command arguments and log hashes. This
does not qualify an ARM64 runtime, NVIDIA scanout, a whole guest or hardware.

## Explicit builder integration

The existing builder defaults to an older sealed seven-file native-source
archive. Changing tracked presenter files alone does not affect that archive.
The immutable exporter, bounded archive reader and paired
`--native-source-archive` / `--native-source-sha256` interface are reused from
preserved local `29621fa2b6e673ac6200c53d781f2d97e68022e5`. The interface is ported
into this branch's current builder rather than replacing that builder. Its newer
CPU/cache flags, named gates, receipt fields and conservative/direct defaults
are retained. The legacy native archive and its fixed digest remain the default.

Fresh archive controls passed all 34 cases with the preserved legacy and v4
archives as format fixtures. This rechecks the current reader/exporter/CLI,
not the old runtime's qualification. A separate parser check accepts the new
archive options together with experimental CPU/two-way cache selection and
confirms unchanged defaults. Four Python files compile. Read-only independent
review of the reader/exporter found no blocker; no tests were delegated.

The final seven-file export was generated from clean integration commit
`95382e157d1f5c5607501b30267266dea7004e31`, tree
`efaaef5214be3494ed54c34ef8f67ed37285e6ad`. Independent comparison, without using
the exporter/reader, matched all seven archive payloads to their exact Git blobs.
The selected archive then passed all 34 controls. Code integration commits are
`1fb624d` (classification) and `95382e1` (builder/exporter).

The archive is 9,918 bytes, SHA256
`ecc0cd8c3ab579cfa65dfd3662200240663d98b6c9986d03b28bf6fa5d24f153`.
Builder SHA256 is
`c94b28d7df1176054dcd2bf5c63f12a2d50b198ee415b06cbe58fd279df930c2`;
adjacent helper SHA256 is
`54185802ea7cb699ef1e7b36f3ff4956eb1fd4f201169d537011ad6afa2dea8a`.
Export, fresh raw control logs and local receipts are recorded under
`docs/evidence/p1-native-presenter-integration-20261218`. The legacy archive
there is an unchanged historical format fixture. New receipts explicitly say
`physical_execution: false`; no historical runtime evidence was relabelled.

Staging must keep `native_source_archive.py` beside the builder. The builder
includes that helper and the exact native archive in the runtime package. Add
the paired source options to the independently pinned CPU build invocation:

```sh
--native-source-archive /fresh/native-source.tgz \
--native-source-sha256 ecc0cd8c3ab579cfa65dfd3662200240663d98b6c9986d03b28bf6fa5d24f153
```

Full ARM64 build/qualification and physical execution are still root-owned.
The intended next Skrillex freeze is remote
`fbb22b2938ecc2e33284a1ce4c940f6994afa2a8` / local `929da03`, tree
`b601ebee84716731676e86d73cd2b3721e6d8180`. This is a separate identity from
the native Exoboot export; no old build receipt qualifies that CPU freeze.

## Readback boundary

The existing `p1_native_presenter_readback` arms `glReadPixels` before a swap.
Its buffer is overwritten by every presentation, including cursor and clear
causes. A future real guest frame capture must associate pixels with a successful
resource cause, resource ID and producer/consumer sequence; it also needs an
independent physical output observation. Readback by itself shows producer
framebuffer contents. A 720×1280 RGBA buffer uses 3,686,400 bytes and synchronous
readback can stall rendering. No capture code, sample images or device action is
added in this integration.
