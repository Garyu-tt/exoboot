# Native08 sequential physical CPU controls

The resumed dispatcher is implemented and passes its focused offline contract
suite. All seven artifact size/hash pairs and all four build provenance fields
remain `REQUIRED_NATIVE08_*`. A full native08 build audit must supply those
values before any target use. No physical execution or staging is claimed.

The dispatcher retains the existing native07 ownership, closure and resource
checks while adding three controls. Its exact sequential order is:

1. `x64-pf-continuation`
2. `x64-user-gp`
3. `x64-movs-page`
4. `cache-density-dense`
5. `x64-privileged-gp`
6. `x64-divide-fault`
7. `x64-user-io`

The last binary executes synthetic guest IN/OUT tests. The host-native
`x64-user-io-native-oracle` is excluded. Each control requires its complete,
exact stdout, an empty stderr and exit status zero. Missing, duplicate,
partial or extra output fails the batch. A failed control prevents every
later control from starting.

## Required physical state and bounds

`run RAW END_UTC` requires the coordinator's observed, naturally closed S34
record: boot `6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6`, runner PID `31202`,
start tick `8978916`, start UTC `2026-12-18T23:36:13Z`, and the original S34
runtime SHA256
`4c65312c115d0bdb65d4b6386d306d445dd9a66af54786e7682488037737476d`.
The raw exit status, end UTC, completion file and supervisor completion
marker must agree. All four recorded owners must be absent: runner,
supervisor, memory observer and launcher. No known guest process may remain.
The script never stops S34 to create this condition.

The private target directory is `/run/p0/p1-native08-cpu-control-01`.
An atomic `run-once` directory is created before the first control. Records
are retained after a failed or attempted run. Closure, host identity,
quiescence and binary seals are checked again around each control.

Memory admission requires **128 MiB host reserve plus 100 MiB private control
envelope**, above CMA, with zero swap and no active-guest, RSS or cache
credit. The private envelope is 64 MiB address space + seven staged binaries
of at most 4 MiB each + 8 MiB records/owner allowance. Only one control runs at
a time. Each child inherits verified nice 19 and limits of AS 64 MiB, stack
2 MiB, CPU 30 seconds, wall 60 seconds with 2 seconds of kill grace, no core
and bounded file output.

All 18 unresolved fields are validated with shell builtins before the first
external command, host read or record creation. Once the audited pins are
available, `plan` exposes the complete provenance and artifact list for
review.

## Offline validation and preserved work

`python3 tests/native08_cpu_control_plan.py` completed at
`2026-12-19T12:11:25Z`, exit 0, empty stderr, **106/106 checks passed**.
The exact JSON receipt is `offline-controls.json`.

The checks cover argument handling, refusal of each unresolved field before
any external command, artifact bounds, memory admission, exact output for
all seven controls, S34 closure and all four live-owner refusals. Whole
dispatcher fixtures establish seven-control ordering, fail-stop after the
second, fifth and seventh controls, retained failing status, and run-once
refusal. These fixtures run sealed shell programs with synthetic closure and
admission; they do not execute target CPU code or qualify real mounts,
physical host identity or hardware timeout behavior.

The interrupted uncommitted script and test were copied before inspection
to `.git/native08-resume-preedit-20261219T1211Z`. Their bytes were retained
unchanged in this commit:

| File | Bytes | SHA256 |
| --- | ---: | --- |
| `tools/p1/native08_cpu_controls.sh` | 13843 | `b4c9a87c1444dc5206018d785dde57dc6124fd51e99fa55d013018aaa4364b68` |
| `tests/native08_cpu_control_plan.py` | 13467 | `1272feeb5ff83c70eb5a28b53ddefc39ebf597893485f7c0af2c6548f988258a` |

The native07 dispatcher remains byte-identical to Exoboot base commit
`6c92fb608a4909dcde33e6fd15d9f05cd2ee6326`, SHA256
`3bf433163b9a2e6f1f64a7efc3e91546ec095d7be644cf4504b6577e210a51fa`.
`validation.json` records the command, result and file identities.

## Next required action

Independent review may use the exact script/test hashes above. After the
complete native08 build and artifact audit, perform a pin-only update using
that audit's source commit/tree, builder commit/file hash, and seven actual
static AArch64 artifact sizes/hashes. Rerun the same offline suite and retain
its new receipt. The physical operator must then obtain a fresh exact S34
closure and quiescent host state before any transfer or invocation. These
component controls do not establish Linux boot advancement, KDE or graphics
acceleration.

## Independent closure follow-up

The initial dispatcher checked that `completion.json` was a regular file but
did not inspect its contents. Three negative fixtures (empty, malformed and
contradictory completion records) each reproduced acceptance of an invalid
record on commit `164e60cf6a36807d8548dc0e4a4d43ce6efe0fc0`.

The follow-up compares the complete file against the deterministic S34 writer
output, including its schema, observed raw status, false acceptance claims and
frame-evidence text. It retains the original ownership, quiescence and resource
gates. The same three regressions now refuse the bad records, and the complete
offline suite passes **109/109** checks. `closure-review.json` preserves the
before failures, after results and exact script/test identities. Original
qualification receipts above remain historical records of the initial commit.
No target, guest or physical execution was performed during this follow-up;
all 18 native08 build/artifact fields remain unresolved.
