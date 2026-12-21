# Selecting the hosted layout in the v2 builder

The default build still selects neither hosted layout. Request exactly one
of `--with-installed1216` and `--with-installed1280` for a hosted build.
The matching runtime selector is a separate argument. The builder checks
both names in the final executable's usage text. A 1,216 MiB build also
exercises the original 1,280 MiB selector and size as rejection cases.

| Item | 1,216 MiB | 1,280 MiB |
| --- | --- | --- |
| Make inputs | INSTALLED1216 | INSTALLED1280 |
| Build macro | SKR_REPLAY_INSTALLED1216=1 | SKR_REPLAY_INSTALLED1280=1 |
| Runtime | 1216 with --installed1216 | 1280 with --installed1280 |
| Expanded initrd location | 0x49f01000 | 0x4df01000 |
| Receipt control | installed1216_control | installed1280_control |

For GPU submission counters, both variants also require explicit
`--with-gpu-submits --fixed-cache-diagnostics --native-cache dense-two-way --cpu-profile experimental-amd64-v1`.
The auditor checks the selected Make and compiler flags, the adapter,
the selected header, and the shared header in the
[new source tree](https://github.com/Garyu-tt/skrillex/commit/6f49ee1b1cc4541cad1db3cb0624d9dd1120a13d).
The historical layout had only two source files. Its existing receipt
format is retained for old trees.

## Verification

Run the following from the Exoboot tests directory on Linux.

```sh
for opt in -B -BO
do
  python3 "$opt" -m unittest fixed_cache_diagnostic_builder_gates \
    installed1280_builder_gates gpu_submit_builder_gates \
    installed1216_builder_gates hosted_layout_audit_gates || exit 1
done
```

All 44 tests passed in both modes. These tests use synthetic command
records. They cover mutually exclusive choices, missing or replaced
sources, different layout reports, inconsistent flags, the synthetic
initrd and COW control, package metadata and qualification receipts.

Separately, the auditor read the existing
[1,280 MiB submission-counter package](../p1-stock-native18-candidate-20261221/observed/)
against its original source checkout in both Python modes. Both reports
matched the saved audit byte for byte, SHA-256
`25c7df4bdbb08a21b60129f03b9e9a8851dc7ff4d872ca28353362941f88b069`.

These checks qualify the selection logic. They do not establish an
integrated 1,216 MiB package, guest GPU work or physical readiness.
The [memory arithmetic and parser checks](README.md) remain separate.
