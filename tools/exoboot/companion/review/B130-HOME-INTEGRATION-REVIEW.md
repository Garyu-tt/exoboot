# B130 / R04 Companion Home integration source review

Date: 2026-12-17. Reviewer: `skrillex_b130_audit`, independent of the
`extract_requirements` agent that implemented the Home change.

**Verdict: APPROVE_SOURCE for an offline native preview build.** This report
does not claim Windows execution, UI Automation acceptance, physical theme
synchronization, a measured latency, or Ubuntu boot qualification. Firmware
binding review and its ARM build are separate from this Companion gate.

## Reviewed source identity

The starting product is the preserved R04 source export based on R03 commit
`b0737db613d491d8c71fb6db922cc891b322c5c5`. Its exact 113 product inputs have
the content digest
`e49e60b69a632fdcaeb4068ba0157564072c664ddff8c20d2388d028ad9f2269`.
The 126-file transfer included the review/reproducer material as well. The
original R04 freeze is retained unchanged as historical evidence.

The reviewer compared every file in `source-freeze-r04.json` with the current
integration working tree. The only changed frozen product input is
`tools/exoboot/companion/src/ui.cpp`:

| Input | SHA256 |
|---|---|
| Preserved R04 ui.cpp | `1bb5d1c76306c121ce1e5e544179d95cd6f381fdb7239bc652071c0ec85f324c` |
| Reviewed Home ui.cpp | `8bf77a6b4e9d2336d88ca27926d3bf8c626b38b3bd232d79694255f877460f80` |
| Current complete product digest | `4124d13b48326212d7f5c2c1c0830799cade93b43167cb04a34b84ad9d60f3ec` |

The preserved R04 receipt records two clean builds with nine equal PE outputs,
including Companion SHA256
`acd2dcab30a33f9bfdc5e094ca3fa444711e31a53282b0e0533d6e18b8024040`.
Its qualification is `PASS_BUILD_ONLY`, with `windows_executed=false`. That
receipt applies to the earlier R04 bytes, not to the changed Home source.
The native and reproducer source reviews in `design/exoboot-ui-r04/review`
remain the recorded baseline review; the actual R04 implementation and its
telemetry, owner, shared registry, and session boundaries were inspected during
the B130 handoff audit. This delta changes presentation geometry and focus only.

## Exact Home delta and independent checks

The implementation adds `home_workspace()`, whose predicate is the exact
canonical route ID `exoboot/home`. It does not equate Home with
`UiPage::Dashboard`: Device / Hardware and Boot / A/B slots reuse that renderer
but retain their hierarchy columns. The shared registry, route definitions,
parameter providers and transport services are unchanged.

On Home, `sidebar_` ends at `rail_`, so content placement, clipping, footer and
available width share the enlarged workspace. Other routes continue to use
`rail_ + middle_`. The hierarchy background, separator, hierarchy rows and quick
switches are not drawn or positioned on Home. Layout clears each control's
placement and availability before placing the active view, so hidden controls
from the previous route do not remain active in the reclaimed area.

The reviewer traced keyboard/controller focus through `navigation_ids`,
`column_controls`, `focus_navigation`, `focus_column`, `navigate`, and the
existing Tab/F6 handlers. Home excludes the hidden hierarchy from the logical
control list; F6 skips an empty column and Tab follows only available columns.
Left/Right skip focus region 1 by applying the existing shared focus transition
twice when needed. The shared core's Left/Right operations only bound and
change `focus_region`, so the extra transition cannot activate a route or
parameter. Empty detail content focuses the window without recursion.

Zephyr shade retains its own hierarchy and detail geometry using
`rail_ + middle_ + padding_`. Opening it on Home therefore does not put its
detail action over the four shade section controls. Its own keyboard path runs
before normal column navigation. Opening/closing the shade continues to use the
existing focus restoration and does not change Home's content width or route
identity. Existing scroll state and editor lifecycle paths are retained.

The delta does not change sensor units, freshness budgets, authenticated MEAPI
requests, owner versions, mutation retries, guest eligibility, provider
readiness, USB ownership, durable settings, or the source palette/assets.

## Verification performed and remaining acceptance

`git diff --check` passed. The exact frozen-input comparison above passed for
the 112 unchanged product files and identified only the reviewed `ui.cpp`.
The current content digest was calculated by the unmodified
`scripts/review_gate.py --digest` implementation.

During this integration, the unchanged portable shared core was compiled and
executed with native GCC against its existing tests: 3,024 registry/router/
theme/wire checks and 1,354 synthetic Zephyr adapter checks passed. The current
gateway interface Python tests passed 28 cases and the browser theme tests
passed 19 cases. These support the shared contract baseline; they do not
execute the changed Win32 presentation code.

The next supported verification is the pinned Windows x64 preview build,
followed by offline GUI/UIA checks for Home, Hardware, A/B slots, the four
other root sections, keyboard/controller focus, resize and the shade on Home.
The current source review authorizes that preview build. It does not authorize
or report any deployment, boot-slot operation, USB command to a console, or
physical acceptance. Slot A, the shared IPL and the Ubuntu witness are outside
this presentation change.

The gate must be recorded with the normal `--record` operation, then verified
with `--check`. A later product-input change invalidates this verdict's digest
and requires a review of that change; the earlier R04 freeze must not be edited
to make changed bytes appear historical.
