# R03 progress — 2026-12-17

## Completed

- Fresh R02 checkpoint, exact published base and writable server state checked. Work is isolated from delivered R02 artifacts and active firmware/Skrillex worktrees.
- Connect's delivered R02 binary received its previously blocked dropdown regression on Windows: open across background updates; Escape rollback; Enter/click commit; focus and semantic RU/EN labels. Historical input-blocked and guarded tray attempts are retained separately.
- Three scoped native UX fixes received independent source review before new R20 manifests and server compilation.
- Host interface import received independent review. A FULL-versus-consumed-rejection sequence bug was fixed and re-reviewed. All 87 targeted Python checks executed successfully; zero skips, failures or errors.
- Read-only Web theme adapter and semantic graph rendering received independent source review. A stale-theme media-query revival and QA cleanup defect were corrected before execution.
- All 22 Node checks passed (19 theme/codec/lifecycle plus 3 existing console checks), with zero skips. Actual Chromium 156 passed 32 checks through the real loopback gateway and a synthetic owner, with zero JavaScript runtime errors.
- Both changed Windows apps were cross-built twice in clean server directories. Every output in each pair is byte-identical. The ancillary test executables also match their already-executed R02 versions.
- Two actual browser captures were inspected: RU theme-follow status explicitly identifies the synthetic owner; telemetry shows the new trace/fill color and preserves an unavailable-data gap.

## In progress

- Connect R03 passed the targeted short-height native list and complete popup regression at observed 120 DPI. Its owned offline process closed with ordinary profiles and autostart unchanged.
- Remaining Windows scope is currently blocked by fresh, externally active held-button input: normal Connect tray flow and the new Companion Inspector resize case. The guard is retained; no global release or foreign-window interaction is attempted.
- Public source/binary correspondence and review evidence are saved. Windows qualification is explicitly partial; see review/windows/R03_NATIVE_WINDOWS_QA.md.
- Exact-source publication, source/binary packaging and Library delivery.

## Not claimed

No physical firmware update, console reboot, real-owner latency measurement, OS overlay binding, A/B recovery test or hardware acceptance was performed in this increment. Previously built target binaries are not rebuilt or relabelled as R03 without a source change.

## New main executable identities

| Application | Bytes | SHA-256 |
| --- | ---: | --- |
| ExobootCompanion.exe | 1,815,552 | `a5970906c32d54bea02f9023ad9d1034d3aa738e9228ad79d50afa2960740f8e` |
| ExobootConnect.exe | 1,470,976 | `62380bf3ebe7fb4f4741b85cd971d5c9ea2f17a16622b4f9b8ada2acf1f1f502` |

The synthetic Chromium run observed a changed theme and a new KVM frame in 59.26 ms. This is one fixture measurement, not a physical Switch latency result or a worst-case bound.

Publication/CI/Library status is recorded in the final delivery report outside this frozen Git tree. This file records the implementation and acceptance state at source freeze.
