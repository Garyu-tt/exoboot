# Native presenter integration controls — 2026-12-18

This packet qualifies source selection and software callback diagnostics, not
an ARM64 runtime, whole guest, NVIDIA output or physical Switch. The new export
contains production code reused from the preserved PR #291 worktree. No
generated desktop image or substitute guest UI is part of the production code.

## Exact selected input

- Code commit: `95382e157d1f5c5607501b30267266dea7004e31`.
- Code tree: `efaaef5214be3494ed54c34ef8f67ed37285e6ad`.
- Archive: `native-source.tgz`, 9,918 bytes.
- Archive SHA256: `ecc0cd8c3ab579cfa65dfd3662200240663d98b6c9986d03b28bf6fa5d24f153`.

`native-source-export.json` records all seven Git paths, blob IDs, byte lengths
and SHA256 values. `integration-seal.json` records an independent comparison
against immutable Git bytes and hashes of the builder and its required helper.
The evidence commit is deliberately later than the source commit to avoid a
self-referential archive identity. Export and control receipt paths retain the
original local execution locations; their bytes have not been edited.

## Fresh controls and limits

`counter-controls/` retains the actual seven command records and raw outputs.
The baseline fails the expected missing-classification assertion. The integrated
presenter passes optimized and ASan/UBSan runs with llvmpipe. These tests use
real presenter callbacks and portable GPU cleanup, a software pbuffer, mocked
native output and mocked EGLStream counters. Their CPU texture data are test
fixtures; they do not represent a guest desktop.

`source-controls/` retains the final 34-case receipt and CLI outputs for this
exact new archive. Controls cover the original fixed default, exact inventory,
bad hashes/lengths/identities/paths, links and duplicates, archive size bounds,
paired-option refusal before output creation, and deterministic Git-object
export despite dirty checkout files. `builder-cli-check.json` records preserved
CPU/cache defaults and acceptance of all three independent explicit selections.

The original `legacy-native-source.tgz` is copied byte for byte from the
preserved `p1-native-presenter-runtime-v4-20261218` packet at local `29621fa`.
Its SHA256 remains
`670a78a4eb07ffb3c861e49c3364bff4a3752eeaa5f5c99e0f426efdabed9b19`.
It is a historical format fixture, not a qualification of new source.

Repeat the small archive controls from the repository root with a fresh output:

```sh
python3 -B tests/native_source_archive.py \
  --legacy-archive docs/evidence/p1-native-presenter-integration-20261218/legacy-native-source.tgz \
  --candidate-archive docs/evidence/p1-native-presenter-integration-20261218/native-source.tgz \
  --artifacts /fresh/native-source-controls
```

The Mesa runner's exact arguments and source seals are in
`counter-controls/commands.json` and `counter-controls/result.json`.
Full ARM64 compilation, the builder's existing CPU/cache gates and the actual
physical run remain necessary before making any claim about that runtime.
