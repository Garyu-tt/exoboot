# P0 Profile14 firmware receipt correction

## Why the existing gate failed

The completed GitHub Actions observation is for PR head
`2dff57c9a0881ffdc4e521fdad991ee4cab70305`: 68/68 push workflows succeeded;
71/72 pull-request workflows succeeded. The failure is
[R228 profile14 direct-Linux lab build, run 50189880459](https://github.com/Garyu-tt/exoboot/actions/runs/50189880459),
firmware job 154784159861. Its host-policy job passed. The firmware compiled,
linked, and passed the checked-CPU/cache/authentication relocation checks. Its
last comparison still required the historical `8ecee23e` Profile14 SHA.
Diagnostic, cache-v3, the subsequent default/profile7 checks, and receipt
upload were skipped in that job. Skipped steps are not passes.

The P0 source change `0bc476334cb1cb2ce09554523d420c6a3e4775f0` introduced a
shared journal-state policy for optional protected-A/trial-B selection. The
legacy mode retains its reviewed trial-A admission semantics, but the refactor
changes its compiled image. The measured standard Profile14 binary is eight
bytes larger than the historical pin. This correction changes receipt values;
it changes no firmware implementation, runtime digest, admission condition,
or test assertion other than the measured image identities.

## Reused completed CI evidence

Both CI jobs checked out synthetic PR merge
`4c8bb6a5a86c34543d072e8d88eb1cfd918d8681`. The saved
[GitHub compare result](ci-2dff-merge-source-compare.json) reports no changed
files from the exact PR head. Both used
`devkitpro/devkitarm:20260610`, container digest
`sha256:116afba8df8453961de2936ffab20dd441edf4d682856c1ec8b0e53d7ed0bbf5`.
Both built with `EXOBOOT_LINK_MAPS=1 EXO_AB_TRIAL_HOLD=1
EXO_CCPLEX_CHECKED_POWER=1 EXO_R228_PROFILE14_LAB=1`.

The independent successful
[fixed-asset workflow, run 50189878758](https://github.com/Garyu-tt/exoboot/actions/runs/50189878758),
firmware job 154784153662, produced the same Profile14 BIN size and SHA as
the failed hash-comparison job. It also passed the unchanged default and
profile7 image pins. Those completed builds were reused rather than rerun.
CI exposes matching BIN identities here; it does not provide an ELF
reproducibility comparison for this pair.

[ci-2dff-reuse.json](ci-2dff-reuse.json) preserves exact counts, step outcomes,
job links, arguments and measurements. [Selected decoded job-log lines](ci-2dff-selected-lines.log)
retain the actual commands and observed output. The original connector-decoded
intake log identities are recorded in [ci-log-sources.json](ci-log-sources.json);
these text receipts are not raw Actions ZIP downloads.

## Isolated builds for the skipped variants

The new builds use source `47862dbe3d097b8d97ebcf8e74e0f42cfa801fab` in a fresh
Yoda clone. Only documents and `CONTINUITY.md` changed after the P0 policy
commit; [source-equivalence.json](source-equivalence.json) records that check
and the exact five production file identities. No source was modified in
the clone. The historical matrix and source copies remain untouched.

The [driver](build-p0-profile14-ci.py) builds only diagnostic v2 and cache-v3,
twice each, in four previously absent build/output directories. It verifies
all ten toolchain files against the unchanged historical
`nyx-final-builds.json` receipt before compiling. It removes inherited feature
and make overrides, retains the checked CPU/cache/thermal link checks, verifies
the compiled flags, and refuses an unexpected `EXO_R228_PROFILE14_TRIAL_B`.
There is no full matrix, manual CI rerun, firmware deployment, or hardware
operation in this receipt correction.

The new images select the legacy mode because those are the existing CI
configurations. They are **build-only** and do not authorize a trial of the
protected working slot A. The separate opt-in protected-A/trial-B cache image
has a different earlier build receipt and is not substituted for these pins.
The physical hosted Linux observations remain separate evidence; no direct
bare-metal boot, ownership, CPU/reset or guest-shell qualification follows
from these firmware builds.

The B130 eight-build ledger, its historical hashes, the original CI failure,
and the older runtime/physical trial records are retained. The immutable
cache runtime SHA remains
`fc396a9f7adae01b340dcc32c765ae4bb3ac599532fc4bd2a507ca361226a90e`.

## Measured result and narrow validation

The [final ledger](ledger.json) is 35,950 bytes, SHA256
`d93d5e576f322ff13081b15c721d0878fecff27242cf2a7f15fac22145e081aa`.
All four fresh builds passed; each took about 33 seconds. Both independent
pairs match for BIN and ELF. Link maps contain different build-directory
paths and are recorded separately rather than claimed byte-identical.

| Configuration | Nyx bytes | Nyx SHA256 | Evidence |
| --- | ---: | --- | --- |
| Standard Profile14 | 824093 | `db7bd5247d5640fa7db76dfad9814c69cff21f122e0db981157441e3da55d0d3` | Two completed independent CI jobs, matching BIN |
| Diagnostic v2 | 824845 | `b745d7eaa312d16a0ea8a19ea349f358aec664510e117cc0d2a708f755dc06de` | Two fresh Yoda builds, matching BIN and ELF |
| Cache/MMU v3.1 | 824965 | `9a77de0020653ae16886865e36d6758a723576443de5b25d4541a61b9393aca8` | Two fresh Yoda builds, matching BIN and ELF |

Diagnostic ELF is 5,462,884 bytes, SHA256
`e6caea204282f4ce7167ba8efdfdd65482202ccc588a37815b792dfd9d2b8c4a`;
cache ELF is 5,463,536 bytes, SHA256
`8129a9813a8bc05441081feae3fc80b27581bee20ba655dd5b0dad5e5cb28065`.
Each build retains 23 warnings, with the same warning set as the historical
variant after normalizing changed line numbers and output paths. That set
includes the existing RWX LOAD-segment, misleading-indentation and unused
declaration warnings; it was not suppressed or treated as a new physical pass.

Exact raw compiler logs match the ledger SHA/size values. The first text-mode
import normalized one compiler progress carriage return in each log and was
rejected by SHA verification. A subsequent base64 transfer preserves those
bytes, protected by scoped Git attributes. No compiler/build retry resulted
from this receipt-transport correction.

`python3 -B -m unittest tests.test_linux_direct14_cache_v3_source -v` passed
all three affected source-contract tests; [output](cache-source-check.log)
and [command receipt](cache-source-check.json) are retained. The source checks,
runtime pin, safety guards and workflow structure are unchanged. The only
active CI expectation changes are three firmware SHA256 values and the cache
image size, with the corresponding cache test expectations. This local result
does not claim that a later GitHub HEAD has passed its full CI run.
