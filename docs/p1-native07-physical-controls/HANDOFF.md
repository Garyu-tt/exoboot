# Native07 sequential physical CPU controls

Prepared for the root coordinator. No target transfer or execution is claimed.
All four artifact pins deliberately remain unresolved until the complete
native07 build and independent audit finish. `run` refuses before hardware
reads or record creation while any pin is unresolved.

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

Root must bind all four sizes/hashes to the final assertion-enabled, full
five-flag compile records, fresh numerical archives and static ELF identities
before staging. Source/flag strings alone do not prove a binary's origin.
No Linux boot, KDE, graphics result or physical performance is established
by this preparation or by the eventual component controls.
