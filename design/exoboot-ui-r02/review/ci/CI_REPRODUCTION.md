# R02 CI reproduction and receipt correction

**Five profiles, two fresh builds each: matching bytes and SHA-256 for all ten
builds.** These are build and synthetic-test receipts. No image was deployed or
executed on a physical Switch, and no new physical qualification is claimed.

## Exact source and environment

The failing [PR276 run](https://github.com/Garyu-tt/exoboot/actions/runs/49967325418)
used head `e510e3dcff6d56fe66c7f26324c48ed9780f37b6`, tree
`d28c711cb53e2a608f0c6fc16971532fcba4e84d`. Its GitHub test merge
`259db91f753d13f18462c354159554ec38eec99a` has the identical tree. Each server
build used a separate fresh worktree from that source, validated all eleven
listed inputs of the existing R20_NATIVE gate, and retained a clean tracked
source diff after building. The gate SHA-256 was
`90cf914bdcdce679981a6f062abbe0ef6fdd25693b9c8aa25dc60a3969efc429`.

The CI container is `devkitpro/devkitarm:20260610`, OCI index digest
`sha256:116afba8df8453961de2936ffab20dd441edf4d682856c1ec8b0e53d7ed0bbf5`.
Its Linux amd64 manifest
`sha256:15b79ce75822c289538d8153da5fa7aafe5e6adc32ad8a575a197beca0f0761b`
and both SDK layers were matched to the existing private mirbi-linux extraction.
The compiler was devkitARM GCC 16.1.0. No system package or SDK was installed on
the owner's Windows computer; builds used the already available isolated server
SDK and at most two make jobs.

## Reproduced images

Both attempts of every row produced the exact result below. Full make logs,
flags, source identities and hashes are included in
[CI_REPRODUCTION.json](CI_REPRODUCTION.json) and [logs](logs/).

| Profile | Bytes | SHA-256 |
| --- | ---: | --- |
| Default | 745261 | `a5b71604a7dcaa3f32c5f2e4105be5e41d172388a1e612fbbc5ec9c107b97cc8` |
| Profile7 | 754165 | `3bf73da4e4508dc9576e487c0886a3a2b485827ecb655345b05dc34e72604631` |
| Profile14 | 768269 | `b05d1a5a4500880ea30186a513e26fd2a4b6bb9bfde7df40f4044a9736056166` |
| Diagnostic v2 | 769029 | `e5e0815d04ffde2625fecc7b9cfddd3e8290d7e81ecd5b599eeae39413efa24c` |
| Cache/MMU v3 | 769141 | `71011f3dd24055f67fde1fb14f9806ab779bb292b63c3994e4e53e9c0385c6d3` |

Profile14 also matches the image actually printed by the original failing CI
job. Its checked-power/cache/hash-call symbol and relocation checks passed in
both server attempts. Diagnostic and cache-v3 retained the workflow's fan and
checked-temperature relocation checks. The default image also matches the prior
reviewed R02 build with `EXOBOOT_LINK_MAPS=1`; map emission does not create a
different receipt here.

For reproduction, use a fresh checkout/worktree of the stated source on an
isolated Linux server and the pinned SDK/container. Set `DEVKITPRO`, `DEVKITARM`
and the compiler/make `PATH` to that SDK. Start each attempt with no `build/` or
`output/` directory; do not reuse another project's build directory.

```sh
make -C nyx -j2
sha256sum output/nyx.bin
```

That is the default build. For each other profile add
`EXOBOOT_LINK_MAPS=1 EXO_AB_TRIAL_HOLD=1 EXO_CCPLEX_CHECKED_POWER=1` and exactly
one selector from this table; repeat in a second fresh worktree:

| Profile | Selector |
| --- | --- |
| Profile7 | `EXO_R228_PROFILE7_LAB=1` |
| Profile14 | `EXO_R228_PROFILE14_LAB=1` |
| Diagnostic v2 | `EXO_R228_PROFILE14_DIAGNOSTIC=1` |
| Cache/MMU v3 | `EXO_R228_PROFILE14_CACHE_MMU=1` |

Nyx's Makefile uses fixed `Versions.inc` values and strips ELF metadata with
`objcopy -S -O binary`. No Git/date/time injection was found in the linked source
or Makefiles. The workflow's checked-out commit is written later to a separate
`BUILD_INFO.txt`; it is not embedded into these images. Subsequent test, receipt
documentation and Windows-only Connect changes do not change the reviewed Nyx
inputs used for these values.

## Inherited host-test failure and scoped fix

The original host job aborted in the MEAPI test callback: its negative opcode
`MA_LINUX_DIRECT14_READ + 1` had become the valid telemetry command `0x21c`.
The fixture was byte-identical to the older 46b base. The exact test-only fix
from [PR272](https://github.com/Garyu-tt/exoboot/pull/272) was reused: a
`UINT32_MAX` denied sentinel, a static allowlist assertion and three negative
probes. Production opcodes and dispatcher policy were unchanged.

The corrected fixture SHA-256 is
`06174f6211e8ee2778e7c53dae3a3382bd714918802503c0db60d152618786e0`.
All three synthetic configurations (default/profile7/profile14) passed with the
existing private host GCC 14.2.0, each reporting 200 simulated sessions and the
48-read/12-window screenshot fixture. None opened a physical interface.

The existing five Python suites from the failed workflow's host-policy step
passed **24 tests** after applying the metadata correction:

```sh
python3 -B -m unittest tests.test_meapi_linux_direct14 \
  tests.test_meapi_linux_direct14_diagnostic \
  tests.test_linux_direct14_diagnostic_source \
  tests.test_meapi_linux_direct14_cache_v3 \
  tests.test_linux_direct14_cache_v3_source -v
```

The separate exact-source receipt check verified the five reviewed metadata
files, unchanged runtime digests and ten protected source/history files, matching
documentation sizes, and the workflow bodies after reversing only the approved
literal values and step label. Its [result](logs/receipt-check.log) and the
[Python output](logs/python-source-tests.log) are preserved. Scoped
`git diff --check` also passed.

## Preserved boundaries

The existing SHA/size guards remain strict. The standard, diagnostic and cache
runtime asset digests, selectors, timeout, fan/thermal checks, profile isolation
and non-confirming trial flags were not changed. Historical physical hashes are
retained separately in the documentation; the new profile7 value is a build
receipt. Old PR272 image hashes were not copied to R02, and a single CI output
was not accepted without the clean reproduction pairs.

This record describes the completed private source/build checks and the
original failing Actions run. It does not claim a later GitHub workflow passed:
the publisher must inspect the final published head independently.
