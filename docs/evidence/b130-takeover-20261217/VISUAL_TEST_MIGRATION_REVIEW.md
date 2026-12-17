# B130 Visual test migration: independent review

## Verdict

**APPROVE_TEST_UPDATE. No open review findings.** The two test changes follow the existing shared-navigation, Home-layout and theme-owner implementation. They retain failure assertions and strict host compilation, and add coverage for the lifecycle and delegation boundaries that the former mocks could not represent.

This review applies to the following uncommitted test changes over `775e761706c144d55208d2e30a45362c0e1e0cc6`, on `integration/b130-shared-ui-20261217`. It does not certify a later GitHub Actions run. The parent reviewer supplied the complete affected local sequence; this reviewer inspected its logs and performed only the targeted negative controls described below.

| Reviewed file | SHA-256 |
| --- | --- |
| [`tools/check_obsidian_visual.py`](../../../tools/check_obsidian_visual.py) | `02aa7492be1d11923d80ba6eb2bdba9e74b84538a4a9ef1e79af029a5e43316e` |
| [`tests/exoboot_detail_navigation.c`](../../../tests/exoboot_detail_navigation.c) | `68bc89f4614f559cea0b96661655d10fb06f571d6806ab7c9ee819d8598d5221` |

The reviewed delta changes tests only. The production directories, Companion product inputs, firmware build rules and review gate were unchanged at final inspection. No firmware or PE rebuild, gate re-record, physical operation or new Windows acceptance run was performed for this delta.

## Admission and cleanup

The Python source checks now locate admission in the actual `_exo_shared_navigation_admit` helper. The generated C include contains that helper's production body. It is not replaced with an always-successful admission mock. The sidebar must call the helper before changing the active tab; when the shared presenter is active, it delegates through `exo_shared_nav_open_legacy(page)`.

The assertions retain all relevant stopping conditions: bounded attempts with `attempt >= EXO_DETAIL_LIMIT`, a live and selectable close target, the expected hit target, strict reduction of the detail count after a close callback, and refusal while `do_auto_reload` is set. The count check rejects a callback that closes and recreates a detail at the same depth. Invalid page indices are rejected before the shared boundary is invoked. The attempt bound is checked against the actual source; the runtime cases exercise progress and refusal rather than claiming to exhaust every possible attempt sequence.

The C harness executes the actual GUI detail-stack, cleanup, viewport, admission and sidebar fragments. Its shared-presenter functions record accepted page calls and supply geometry; they do not implement a second canonical router. This preserves the distinction between testing GUI integration and requalifying the portable core or full renderer.

The LVGL lifetime model now marks a window's Back and content objects dead before invoking parent cleanup. The theme-cleanup callback verifies that the dying detail has already been removed from the actual detail stack, that `close_btn` no longer points to its Back object, and that trying to restore its viewport performs no geometry writes. Surviving details and their content remain live and can be restored. Reset verifies that all allocated mock objects are dead and retired stack slots are clear.

There are **48 cleanup permutations: 24 in each of the legacy and shared-active modes**. Both admission paths also cover disabled, occluded and stale Back controls; partial unwind followed by a blocked parent; refresh and stalled close callbacks; depth overflow; reload refusal; invalid page indices; WLAN draft cleanup; and accepted delegation history. A shared-boundary rejection is covered before mutation.

The geometry tests consume actual GUI viewport calls with explicit mock bounds: normal detail `(384, 32, 896, 688)` and Home `(128, 32, 1152, 688)`. They retain `EXO_VIEW_W` as content width and check creation/restoration. These are integration checks with supplied bounds, not a new execution of the native shared renderer, a screenshot comparison or physical display acceptance.

## Palette and legacy migration

The revised palette checks distinguish the three existing cases instead of requiring one constant palette everywhere:

| State | Required source behavior |
| --- | --- |
| Theme owner ready | Read the owner's dynamic color roles. |
| Owner unavailable, neutral/default theme | Use the canonical EXO constants. |
| Owner unavailable, custom theme | Preserve the existing LVGL custom-color fallback. |

The checks retain sidebar/header `CHROME` and content `BASE` roles, their style bindings, role application before style-modification notification, and the shared-navigation palette-change hook. Preview rendering must read snapshot `BASE`, `SURFACE`, `ACTIVE`, `BORDER` and `ACCENT` roles. Thus accepting dynamic colors does not remove the default or custom fallback requirements.

The legacy test keeps the old macro classifier's hue range separate from the actual importer's valid range. The compiled importer probe exercises **2,160 valid background/hue pairs**: six backgrounds over hues 0 through 359. It checks preservation of legacy fields, canonical neutral colors and custom base colors. The custom hue-120 accent is `0x01ff00`, consistent with the original integer LVGL HSV conversion; expecting ideal floating-point green would reject the existing integer behavior.

The importer probe also rejects hue 360, `UINT32_MAX`, backgrounds wider than 24 bits and a null output pointer. For invalid non-null inputs it verifies that the output structure remains unchanged. The owner must call the actual importer.

### Closed test-compilation issue

The first probe compiled all of `exoboot/interface/theme.c` under `-Werror` and therefore encountered an existing `-Wmisleading-indentation` warning in unrelated serialization code. The failed attempt remains in [`obsidian-visual-first-attempt.log`](obsidian-visual-first-attempt.log).

The accepted test extracts the exact production definitions required by this importer: `exui_theme_defaults`, `legacy_hsv`, `blend` and `exui_theme_from_legacy`. It uses the existing source-function extraction mechanism and compiles those bodies with their actual header. It does not maintain a separate importer implementation or rewrite production behavior. The probe still uses `-std=c11 -Wall -Wextra -Werror -UNDEBUG`; there is no warning suppression and C assertions remain enabled. The unrelated encoder is outside this probe's stated scope.

## Negative controls

The following controls deliberately broke one property at a time in memory or in task-owned temporary files. Production source files were not mutated. Original baselines passed, and restored baselines passed after the controls.

| Control | Evidence and observed result |
| --- | --- |
| Relax actual admission progress from `>=` to `>` | Compiled successfully; C assertion rejected the close-and-refresh case with `SIGABRT`. |
| Invoke actual theme cleanup before retiring its stack entry | Compiled successfully; C assertion rejected the still-present dying entry with `SIGABRT`. |
| Replace custom base fallback with the canonical default | The actual Python palette test produced one assertion failure and no test error. |
| Replace owner sidebar `CHROME` with `BASE` | The actual Python palette test produced one assertion failure and no test error. |
| Remove the importer's `0x2D2D2D` neutral-background branch | The actual extracted importer compiled successfully; its executable failed the intended canonical-role assertion with `SIGABRT`. |

The first two controls were executed by the C-harness author and independently inspected in [`detail-navigation/receipt.json`](detail-navigation/receipt.json). That receipt records an earlier Python extractor hash, `7860722a54fe874a0a9ee2ddf94e73f49ecdeba29ef7c51fe9fce19644c27acf`; the later Python change narrows the separate importer probe. The final complete Visual run independently confirms the same C harness under the final reviewed Python hash. The receipt makes no claim to run the complete shared renderer.

The last three controls and their positive/restored baselines were executed by this reviewer against the final Python file. See [`visual-contract-negative-controls.json`](visual-contract-negative-controls.json), SHA-256 `03221304e09cf95ee538629e12e2bd3bbf2ad3faa5748cc71b4e391e24eb98b7`. The importer mutant failed its runtime assertion, not compilation. This distinction matters because the first attempt's unrelated warning could otherwise produce a misleading negative result.

## Validation and remaining scope

| Check | Recorded result |
| --- | --- |
| Complete affected UEFI route check | **35 tests PASS; 47 source references**, [`uefi-routes-final.log`](uefi-routes-final.log). |
| Complete corrected Visual check | **46 tests PASS**, including the C harness's **48 cleanup permutations**, [`obsidian-visual-final.log`](obsidian-visual-final.log). Test count remains 46. |
| Configuration commit fault matrix | Strict host compile and run both exit 0; unchanged-source result reused, [`config-commit-check.log`](config-commit-check.log). |
| Companion source admission | Parent reviewer reports the existing `e990ace6a81e38b5aa101b3c2b22fa3fc9d0ab0040fdf1d3e621c099fd567122` gate remains PASS. This patch does not change its inputs or approval record. |

The final Visual log is 1,123 bytes, SHA-256 `9aed931f9a1ad999d3d69d971ff19d1b4d91d48b951e388b9c24ab0bbd8c8490`, and records both reviewed test-file hashes. This reviewer did not repeat the full suites after reading that successful result.

The initial `775e7617` remote CI history remains a failed Visual run: the push had 69 of 70 successful jobs and the PR had 74 of 75, with the same Visual failure after UEFI succeeded. [`ci-775e7617-visual.json`](ci-775e7617-visual.json) is historical evidence, not evidence for a later commit. A new remote result must be assessed separately after publication.

This test migration does not change or relax LD16 owner/admission guards, SMMU contracts, DMA ownership or CPU-reset behavior. Existing physical blockers remain outside these host tests. It also makes no new claim about physical boot, USB operation, end-to-end latency, full DPI coverage or Windows GUI behavior. Previously recorded product builds and Windows acceptance evidence remain tied to their recorded inputs and bytes.

**Disposition:** both test patches are ready for the parent's consolidated test-only commit. No additional source change, build, gate recording or broad local rerun is required by this review.
