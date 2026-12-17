# B130 portable source-gate review

Date: 2026-12-17 (Europe/Kyiv). Reviewer: `extract_requirements`, independent
of the implementation author `skrillex_b130_audit`.

**Verdict: APPROVE_SOURCE for the portable digest-ordering correction and its
focused regression.** The correction preserves review admission and changes
no compiler, linker or resource input. The integrator may now use the supported
`--record` operation for this reviewed source. This reviewer did not record or
edit R20, invoke a compiler, rebuild a PE, operate the laptop, or repeat native
and GUI acceptance.

## Observed failure and source identity

The starting repository commit is
`fa15f72b1d5119d8f19d5755b819556752f11e84`. The preserved R20 source digest is
`4124d13b48326212d7f5c2c1c0830799cade93b43167cb04a34b84ad9d60f3ec`.
On the actual Windows checkout, the original gate computed
`77c8701270a3ddd7d422d6e95006950685d1ef28b51646a075c86d59cc71ec66`
from the same source files and correctly refused the nonmatching digest.

The reviewer independently compared every entry in the actual
[Windows manifest](../../../../docs/evidence/b130-takeover-20261217/portable-gate/windows-before.json)
and [Linux manifest](../../../../docs/evidence/b130-takeover-20261217/portable-gate/linux-before.json)
with local files: all 113 relative paths, sizes and file SHA-256 values match.
The manifests also match the existing integration freeze. This rules out a
changed file or newline conversion as the cause of this observed mismatch.
There are no case-folding collisions among these 113 names.

The old `sorted(set(files))` sorted `Path` objects using their host-dependent
comparison rules. The actual Windows order differs from Linux in 32 positions;
for example, Windows places the `cmake` directory before `CMakeLists.txt` and
`DEPENDENCIES.lock.json`. The reviewer reproduced both digests independently
from the real local bytes using `PurePosixPath` and `PureWindowsPath` ordering.
Sorting the exact relative POSIX strings reproduces the existing Linux order
for all current inputs. The actual Windows manifest independently reports that
same canonical order and the original `4124d13b...` digest before the script
itself is changed. See the
[byte/order proof](../../../../docs/evidence/b130-takeover-20261217/portable-gate/byte-and-order-proof.json).

## Reviewed correction

The production tooling change in
[`scripts/review_gate.py`](../scripts/review_gate.py) is one sorting key plus
two explanatory comment lines:

```python
for p in sorted(set(files), key=lambda p: p.relative_to(ROOT).as_posix()):
```

The key is the same case-preserving relative POSIX name already written into
the hashed record. It does not depend on the checkout's absolute location or
the host path separator. The file selection, exclusions, relative-name bytes,
NUL delimiter and raw per-file SHA-256 calculation are unchanged. There is no
lowercasing of the committed name or normalization of file contents.

The actual selected input set remains 113 paths. Only
`scripts/review_gate.py` changes; the other 112 files remain byte-identical to
the pre-fix Windows/Linux/frozen inventory. Because the gate script is itself
an input, the new complete source digest is:

`e990ace6a81e38b5aa101b3c2b22fa3fc9d0ab0040fdf1d3e621c099fd567122`

The new script SHA-256 is
`997fe570f172d1cc9740b6222362d56acda99363fd2e681cbc74bcd9ffb71e9b`.
The [post-patch proof](../../../../docs/evidence/b130-takeover-20261217/portable-gate/postpatch-proof.json)
records identical new digests for both path-ordering facades over the actual
113 files. The reviewer separately recomputed the new real Linux digest and
confirmed that the only changed selected input is the gate script.

The regression lives in
[`tools/exoboot/tests/test_companion_review_gate.py`](../../tests/test_companion_review_gate.py),
outside the Companion product trees. Its SHA-256 is
`a67aceb20c5565d905c7afeabde7e69b9ed9778030a8c95aac4d01c16252436e`.
The workflow change adds its direct Python invocation to
`exoboot-meapi-web.yml`; it does not remove or bypass an existing step.

## Admission remains strict

The regression invokes the real digest and command-dispatch functions with
temporary files and records. It uses a fixed expected digest over an explicit
path order, including mixed-case and nested names, rather than generating its
expected value with the implementation under test. Its path facades alter
comparison semantics while retaining real file reads. The five tests cover:

1. The same canonical digest with POSIX and Windows ordering semantics.
2. Acceptance of unchanged files with a matching approved record, without
   rewriting that record.
3. Refusal after a file mutation, without rewriting the approved record.
4. Refusal when approval is false, without rewriting the record.
5. Refusal when the record is missing, without creating one.

The reviewer ran
`python3 -B tools/exoboot/tests/test_companion_review_gate.py`: **5/5 PASS**.
The author's [negative control](../../../../docs/evidence/b130-takeover-20261217/portable-gate/legacy-negative-control.log)
substitutes the original digest function and produces the expected two digest
assertion failures and one approval error. It demonstrates that the regression
detects the former ordering behavior. The normal
[regression log](../../../../docs/evidence/b130-takeover-20261217/portable-gate/regression.log)
is retained beside it.

The reviewer also invoked the changed gate's real CLI against the current,
unchanged R20 file. `--check` exits **1** with the existing source-changed
refusal. This is the required result until the integrator records the reviewed
new digest. The R20 file remains byte-identical, SHA-256
`e13277c60f2b36e2c1fc22c3760babd3dce2e55e851fd3f18b8afbef31a8f5e5`.
The patch does not accept both digests, silently refresh a record, change the
approval predicate, or exempt the gate script from hashing.

[`CMakeLists.txt`](../CMakeLists.txt) is unchanged. It runs the gate and fails
on a nonzero result **before** `project(... LANGUAGES C CXX RC)`, so the existing
admission order remains ahead of compiler-identification probes. The unchanged
[`build_server.sh`](../scripts/build_server.sh) independently runs `--check`
before invoking CMake. Neither path obtains new approval through this fix.

## Existing compiled artifacts and runtime evidence

All C, C++, header, generated icon, resource, CMake/toolchain and dependency-lock
inputs selected by the gate are among the 112 unchanged files. The build script
and its flags are unchanged. CMake consumes the gate's process status and keeps
its text in variables for the failure message; it does not embed the digest
into a resource, compile definition or generated program input. The added
regression and CI invocation are also outside the compiled product.

This establishes that the sorting fix changes admission tooling without
changing the inputs that produced the nine existing PE files. No new build is
claimed or needed to validate a sorting-only Python change. The preserved
[two-build receipt](../../../../docs/evidence/b130-takeover-20261217/companion-reproducibility.json)
and [Windows QA receipt](../../../../docs/evidence/b130-takeover-20261217/windows-qa.json)
continue to identify the exact previously built and executed binaries. Their
historical `4124d13b...` source digest must remain unchanged; they must not be
relabeled as fresh builds at `e990ace6...`. The portable ZIP and individual PE
hashes are unaffected by the reviewed changes.

After accepting this report, the integrator should record R20 through the
existing `--record review/B130-PORTABLE-GATE-REVIEW.md` operation and update the
current integration freeze to reflect the changed gate input. Preserve the
original R03/R04 freezes and prior build/runtime receipts. A real Windows
`--check` after that recording is a separate final portability check; **this
source review does not claim that post-record Windows command has already
passed**. The actual pre-fix Windows capture, cross-flavour proof, focused
regression and strict old-record refusal are the evidence reviewed here.

No firmware or physical acceptance is enlarged by this tooling approval.
Working slot A, the common IPL, ownership/DMA/reset requirements and the
separate limits of the existing offline GUI evidence remain unchanged.
