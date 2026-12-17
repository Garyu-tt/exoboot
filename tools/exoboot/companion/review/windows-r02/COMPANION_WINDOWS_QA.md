# Companion Visual R02 — Windows acceptance evidence

**Result: the bounded offline Windows checks and all six synthetic suites passed.
Physical-device and live-gateway qualification remain outside this result.**

This report describes actual execution on 2026-12-17 of
`ExobootCompanion.exe`, **1,814,528 bytes**, SHA-256
`cf8d7fa114d6ba2a963bef6f247bc4a3f771d37c3cf924c535576335a8e7cedf`.
The transfer receipt binds it to reviewed input digest
`ad091a7f60efbe5c065c1b88f4d20ed27a0c5ef546a5f486867064341b3a9fd0`.
The two owned launches used `--offline --offline-profile VisualR02`.

The existing Windows display was at **120 DPI**. The observed outer window
sizes were **1475 × 1000** and **950 × 675**. No system DPI, normal application
profile, owner key or device state was changed. No compiler or SDK was installed
on the Windows machine. The report was assembled from saved receipts; preparing
it did not launch the application or repeat any test.

## Executed synthetic suites

Each suite exited with code 0 and empty stderr. These are current recorded
executions, not claims inferred from an older binary's results. Durations are
test-process wall times, not interface-latency guarantees.

| Suite | Actual stdout result | Duration | Executable SHA-256 |
|---|---|---:|---|
| Protocol | 910 checks passed | 55 ms | `efbf1fb4abe8ab549fd5b994db4864be3583a79432ffec622ebf6510b22a1bb3` |
| Package | 4 accepted, 12 rejected, 512 boundary cases; SHA-256 vector | 35 ms | `30bb7f77ad6f7441f85ed01852c31bfac6097f9d1f0d98fb196bd0330a37ef9a` |
| Shared UI | 3024 checks; synthetic registry/router/theme/wire owners | 26 ms | `6a1ef1cb3459bd8fdd0c7316c439f25b1f06739bb4893767f0005d13b287cb0e` |
| Telemetry | 299 checks; synthetic v1 reply bytes | 24 ms | `1a76c73fc2e870b7afbe704b254a717f2267ddae63a9dc72e60e84bb3dd1ccf4` |
| Gateway | 62 checks; owned ephemeral loopback and synthetic owner | 866 ms | `dd04d23b759554477347d58aa1db525f635e4c5ee6958ba0062720419a12cbdf` |
| Zephyr | 1354 checks; synthetic OS host | 28 ms | `76ff14bf53dc65f38163dc597af3cef35c5134ba51cecb9cfc6aeefe9211c326` |

Full normalized results and receipt hashes are in
[companion-windows-qa.json](companion-windows-qa.json).

## Observed GUI behavior

| Area | Observation and boundary |
|---|---|
| Navigation | Each of the five main roots was selected. Every view exposed exactly five root controls with named Button/Invoke semantics. |
| Zephyr drawer | System, Modules, Connections and Settings appeared as four groups. Tab stayed within its controls. Escape closed the drawer and restored focus to the opening header control. |
| Local appearance | Russian and English labels, dark and light appearance were exercised. The narrow 950 × 675 window retained the roots and working settings controls at 120 DPI. |
| Keyboard | With focus seeded by a physical click on the Theme combo, Tab reached and revealed the Language combo. F6 then visited the root, hierarchy and inspector zones. |
| Caption | Physical clicks maximized, restored and minimized the owned window. The post-minimize restoration used `ShowWindow` on that verified window; it was not a tray-restoration test. |
| Scrolling | Physical wheel and scrollbar-thumb drag moved right-pane controls. The five root rectangles stayed fixed and the mouse button was released. |
| Guest persistence | Guest changed from Off to On and remained On after a fresh isolated-profile launch. |
| Write admission | Theme owner-request/preview actions and value edits were disabled in the tested offline/Guest state. Local property browsing remained enabled because it sends no owner change. |
| Manual update | The manual-risk checkbox was visible and disabled in Guest/offline. This pass did not select or install an archive, consume consent or send an update. |
| Autostart and cleanup | Autostart was Off and disabled. Both owned processes exited; the normal settings file and before/after Run values were unchanged. |

### Retained harness limitations

The first keyboard attempt called UI Automation `SetFocus` on a combo but did
not establish the intended focus. Its `r02-keyboard-scroll.json` is retained as
**non-passing harness evidence**, not as proof of correct scrolling. The later
`r02-physical-focus-scroll.json` records the successful physical-click → Tab/F6
sequence. Off-viewport controls are intentionally hidden from UIA until native
keyboard traversal reveals them.

The second close command's tool channel timed out. A separate read-only process
check confirmed that the process had exited; close was not repeated. Both
process exits and unchanged normal profile/autostart values are recorded by the
final cleanup receipt. A tool timeout is not presented as a successful reply.

## Public screenshots

The following images are direct captures of the verified owned client, bounded
by its visible DWM frame and inset by one physical pixel. They are fresh
captures, not edited historical screenshots. Each public crop is **1457 × 982**
pixels. All three were inspected independently; the three columns, five roots
and four-group drawer are visible, with unavailable device readings shown as
unavailable. Some secondary list descriptions use the intended ellipsis.

| File | Bytes | SHA-256 |
|---|---:|---|
| [r02-public-home.png](r02-public-home.png) | 50,190 | `8e49dd152214b253b22721a2381912265682fbc541dbbbbe64e60fbb183c776e` |
| [r02-public-settings-light.png](r02-public-settings-light.png) | 62,534 | `6be523809ff978a26666f3d5d6a04d0bc202d9f5146c55c0fd0cea91dbdc3f3e` |
| [r02-public-shade.png](r02-public-shade.png) | 48,776 | `12024c3998ee2d3a0f23f18b478d52bc260a3b54c20df4f219ede3a6aeeabce3` |

Only these three designated public crops and the sanitized report/JSON are
publication inputs. The private archive contains 50 raw receipt files and has
SHA-256 `7f5554da142dc65f3d74c33ab4887b01a768d53abe248a6e1e480cf46c4e8cb0`.
Raw receipts containing absolute user paths, any raw edge screenshots and other
private evidence are excluded from the public deliverables.

## Not qualified by this pass

Live USB and console reads; actual owner-theme negotiation, preview/save/cancel/
restore or synchronization; real IPMI/WebView gateway operation; physical
gamepad/XInput; touch gestures or alternate-monitor DPI; archive-selection and
installation UI; A/B flashing, rollback or boot confirmation; diagnostics export
and tray restoration/notifications on this exact R02 binary; and physical timing,
frame-rate or end-to-end performance remain **NOT_RUN** here.

The package and gateway suites exercise synthetic inputs only. The offline
screenshots do not establish a real console connection, a working OS provider
or a recovery guarantee.
