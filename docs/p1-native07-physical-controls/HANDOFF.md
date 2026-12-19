# Native07 sequential physical CPU controls

All four artifacts are now pinned from the completed native07 build and its
verified audit. No target transfer or execution is claimed. The script still
refuses before hardware reads or record creation if any pin is unresolved or
invalid; the offline suite tests a deliberately unsealed copy as well.

The source is Skrillex `073ebcd63f26f1c82c0cc2b7b69019a3310ed28d`, tree
`a30ee877a1260f856f3a20c6cfbe0572084a8fba`, paired with Exoboot builder
`4b5f7e9a59209e3c45c6eeb233474ebcb5ad8462`, SHA256
`d5130abe429cf73a78d1cffeec4d0bc1c77da55e92b5da874050e5725bae996d`.

The launcher executes four static AArch64 artifacts sequentially: page-fault
continuation, user general-protection recovery, REP MOVS and dense fixed cache.
The first three require both reference and native PASS lines, with the MOVS
digest fixed at `ab80888ce08fb07c`. Dense requires the complete five-line
receipt, including every slot and uncached overflow. Duplicate, missing,
partial or extra output, stderr, and nonzero exit all fail closed.

`run RAW END_UTC` binds the coordinator's observed S34 outcome. The script
requires the existing boot, start time, PID/starttime and runtime digest, a
closed supervisor record and absence of all four recorded S34 owners. It also
rejects any other known guest process. These checks repeat before and after
each CPU. The script never stops S34 to obtain quiescence.

The private new target directory is `/run/p0/p1-native07-cpu-control-01`.
Atomic `run-once` creation precedes the first CPU. An attempted or failed run
retains its records and is not silently retried. Each child inherits verified
nice 19, with AS 64 MiB, stack 2 MiB, CPU 30 seconds, wall 60 seconds plus
2-second kill grace, zero core, and bounded output. Memory admission requires
128 MiB host reserve plus an 88 MiB control envelope above CMA, with zero
swap and no active-guest/RSS credit. The envelope covers 64 MiB address space,
four separately staged binaries capped at 4 MiB each and 8 MiB records/owner
allowance. Only one control runs at a time.

The 65 offline checks exercise real shell predicates and complete batch
dispatch using synthetic identity/admission fixtures and sealed shell
programs. The complete case runs four fixtures; failure of the second prevents
later dispatch; an existing once-only guard prevents every fixture. These
checks do not execute a target CPU or qualify real mounts, host identity or
physical timeout behavior. The previous native06 launcher supplies the
already-used priority and ownership pattern.

Independent source review found no blocker in closure, admission, sequencing,
environment clearing, bounds or result validation. The dense literal receipt
matches the retained AArch64 qualification. Review and offline controls refer
to script SHA256
`226d80d8f938ceafc24d48c7e0264afb88b6471123d11b7b4f0786f1bcc4470f`.

## Completed build and pin-only update

The build completed at 2026-12-19T00:58:38Z with all 123 command outcomes
matching their contracts. The auditor verified 246 stdout/stderr hashes,
fresh numerical archives, actual five-flag compiler argv, all required gates,
package/ELF identities and the transfer allocation. Its exact complete report
is `native07-artifact-audit.json`, SHA256
`5da93847b8d9b2f3dc622e0a612e5957e6fa2558c28b50834a34f47a0eea4fa4`.

| Static AArch64 control | Bytes | SHA256 |
| --- | ---: | --- |
| Page-fault continuation | 992328 | `3a534787d0352e440977c3442d3d15b1d95599d35682c2cb986a0739844307c1` |
| User general protection | 992608 | `05d423a6ffce1bf725b8e115d37499fcd533b3533f752e68ebd7650714fac023` |
| REP MOVS | 1129504 | `eb4c4d02c9a7dfaf162042d0347e075a77b1d4378a6b6cfc0f335c26b5c034cc` |
| Dense cache | 926224 | `923d37f02f1c77e6dcc2038b771d4d98aa140c82f5a71d8bd3b7271660f81045` |

Only these eight size/hash assignments changed in the reviewed launcher.
All 65 offline controls pass again; `pinned-offline-controls.json` records the
current script/test identities. The complete audit retains actual stdout,
compile argv and static ELF64LE ET_EXEC/AArch64 headers, with no interpreter
or dynamic segment. Source/flag strings alone are not treated as origin proof.

No Linux boot, KDE, graphics result or physical performance is established
by these build controls or by the future component qualification.
