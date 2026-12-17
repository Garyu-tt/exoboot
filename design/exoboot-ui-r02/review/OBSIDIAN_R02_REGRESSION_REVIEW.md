# Existing Obsidian checker — R02 expectation correction

Scope: only `exoboot-visual-r02/tools/check_obsidian_visual.py` and this review
record. Production GUI, vector/cache, route, theme and low-level sources remain
unchanged. This is a source-only self-review; the corrected checker has not yet
been executed. Python source parsing and `git diff --check` passed without
running the test module or compiling its C fixtures.

Root's corrected-environment regression run completed the route checker with
35 passing tests. The 46-test Obsidian checker retained three stale expectations:
the former 218×64 sidebar controls, the previous local theme constants and the
removed small header-brand helper. The third was a source-extraction IndexError,
not a new C-harness/compiler error. The private GCC loader failure from the
earlier attempt is separate and requires the private library search path.

## Exact changes

- `test_sidebar` retains the five original root identities, order, route index,
  callback and navigation mapping. It now requires the actual full-height
  integer-partition expressions, the one-pixel rail boundary, coverage from
  header to screen bottom and five positive zones differing by at most one
  remainder pixel. The old fixed-height gaps cannot satisfy these assertions.
- `test_r3_palette_is_applied` retains the existing flat-row and custom accent
  assertions. It requires the shared token include and the exact conditional
  branches: canonical `exd_obsidian` roles for the existing default predicate;
  original owner colors for a custom rail, background and header. The separate
  legacy/default-theme predicate tests remain intact.
- `test_r06_compact_top_status` checks the current two header controls, four
  vector status icons and seven text slots as thirteen non-overlapping spans
  inside 1280×32. It verifies that the Exoboot mark now appears on Home through
  the shared target-size vector renderer, outside the neighboring text/metric.
  Existing boot-logo assertions, save ownership, sensor calls, unavailable
  values, changed-text optimization and no-poll/no-mount link assertions remain.

All other 43 test methods, boot framebuffer golden hashes, compiler flags and
runtime assertions are preserved. No test is skipped, caught or converted to
an expected failure. No product operation is invoked by these source checks.

The exact checker and dependency hashes are recorded in
`evidence/obsidian-r02-regression-source.json`. Root must independently read this
delta before authorizing the existing bounded server checker run. Runtime
results will be recorded separately, without claiming target-panel rendering
or physical acceptance from these host assertions.

## Root peer closure and executed attempt 03

Root independently read the complete three-method delta and approved exact
checker SHA-256
`77165cc7e27adea3aebb4fb03f66d41b0008f3c352ff7e6c593e6ebe3c028d76`.
The peer review confirmed that route/callback identity, custom-owner fallback,
sensor text/save ownership, boot framebuffer goldens and all other 43 methods
remain asserted; there are no blanket skips or expected failures.

The authorized server rerun completed with **46 tests, exit 0, OK**: unittest
reported 1.478 seconds; the bounded runner measured 1.619 seconds. The original
nested C/Python fixtures also completed. Frozen GUI SHA-256
`6f92ba522bfc97d282ac4b02ad4a01d33106fbb6ef4bf6c276647a9ecb19a3b6`
was checked before and after. There was no production rebuild or physical
operation. The earlier 35-test route pass was not repeated by this reviewer.

The final log SHA-256 is
`b0e4b59fa018a32057c401149be2baefdfe7908516f12295d114cad7e3c755d4`.
Exact argv/environment, source hashes, timeout state, root peer closure and
original attempts 01/02 are preserved under
`evidence/legacy-visual-regressions/server/`. The complete 15-file evidence
archive transferred with SHA-256
`5b98e7f4e081c7eb4567b2790df7fb29c31272624db1fe706b509fa8b0379340`.
The checker result is a synthetic host regression result, not evidence of
target-panel font rendering, physical input or firmware qualification.
