# Implementation parity and explicit dependencies

Read this alongside GUIDE.md and the per-surface source review. "Implemented"
means saved source, not automatically target-runtime acceptance.

| Surface | Actual frontend integration | Preserved owner | Remaining qualification/dependency |
| --- | --- | --- | --- |
| Exoboot / Nyx | Five full-height vector roots, original two-line folders, safe Inspector, Home brand/version, useful header, four-section top drawer | Existing root registry, callbacks, LVGL event flow and runtime registry | Binary and host fixture passed; physical display/input/performance remain; existing narrow header touch targets |
| Zephyr inside Exoboot | Four presentation groups and widgets over existing capabilities; ordinary close restores view | `exo_zr` module/folder/function definitions | Real-console widgets/animations and gesture qualification |
| Zephyr in running OS | Shared four-group projection, recursive Exoboot alias excluded | Existing right-side host and Capture + HOME contract | No installed running-OS host binding or physical chord test claimed |
| Companion | Common D2D vectors, five roots, three columns, safe hover/focus, common description projection, four-section drawer, explicit gamepad editing | Existing C++ transport/services/settings/theme/package paths | R20 passed, two identical server builds; isolated Windows qualification recorded separately; hardware unchanged |
| Connect | New native observer, URL/status/state reducer, four views, icon/tray/preferences, checked Open and notifications | Existing signed-device gateway and Windows metadata enumeration | Per-binary Windows evidence; current popup/tray input checks and notifications remain separate; actionable WinRT Toast not implemented |
| Web / IPMI | Common tokens/inline SVGs, canonical five roots/twelve existing page IDs, adaptive three columns, drawer, custom power confirmation, locale/theme/graph presentations | Existing HTTP/WebSocket/KVM/input/power/telemetry contracts | Owner settings unavailable through this public gateway remain explicitly disabled |
| MEAPI | Visual status/availability only; no wire opcode change | Firmware MEAPI handlers/client | New functions need real negotiated owner contracts |
| IRIS | Shared icon, Inspector/state designs; existing owner metadata retained | Existing IRIS composition/buffer contracts | Mockup is not proof of scanout/VSync or a new control API |
| ASMODEUS | Shared icon, provider-dependent Inspector and unavailable reason | Existing ASMODEUS runtime work/PRs | No voltage/governor implementation or backend change |
| Memory Fabric | Shared icon and capability-aware Inspector design | Registered owner when supplied | DRAM capacity is not a Memory Fabric provider; no qualified remote provider in audited base |
| Skrillex | Shared icon and boot-profile/availability representation | Existing boot profile and low-level runtime | No low-level source changed; no separate UI found in the pinned audited tree |
| Exodus | Shared asset/token adaptation in separate EXODUSx1 PR428 | Existing shell menu IDs, library/launcher/backend guards | Source review, host fixtures/smoke and two NRO/ELF builds passed; physical NRO execution remains untested |

## Sources and existing work

- R01 assets/HANDOFF: Exoboot PR274, `cf9ff9b9ada756b3314d289116637a037e3af9f6`.
- Current public UI: PR244 head `46b741f4f51efd6525c22e1aa53caa2538a34815`.
- Web parity and semantic input requirements: issues 221 and 239.
- Latest Zephyr four-section drawer direction: owner update in issue 267.
- Connect contract audit: issue 269 and existing `GatewayView`/KVM code.
- Pair/revoke proposal: issue 273, not an existing pairing endpoint.
- Exodus source audit: EXODUSx1 main `eb12bbad256535212c3a5b8760a8f7698a9d80b5`.
- Skrillex audited tree: `eb5cd79e192554eef3b8a71f49257730c673d2d2`.

Companion's earlier shared-interface backend snapshot is kept separately from
this public frontend base. A public visual PR does not silently import that
unpublished firmware snapshot or merge concurrent backend work.

## Theme and update boundaries

Public Web has no owner-theme endpoint, so local appearance is labeled and theme
follow is disabled. Companion uses its existing capability/version check for the
shared extension. Console-side apply latency, cross-renderer live synchronization
and autonomous A/B rollback have not been established by static previews. The
existing explicit per-archive manual-risk acknowledgement is preserved; it does
not override integrity/compatibility/authentication or create missing rollback.

## Artifact meanings

- `screens/*.svg`: editable design references with synthetic data.
- `review/screenshots/*.png`: explicitly identified as design or product renders.
- `generated/*`: reproducible data for renderers, not autonomous business logic.
- Tests: report exact fixture, command, result and source identity.
- Physical Switch: no automatic update, flash, reboot or changed device setting.
