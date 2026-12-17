# R02 visual integration roadmap

This continues R01/PR274 and the existing Companion implementation. It does not
restart R00 or mark earlier physical acceptance as complete.

| Gate | Work | State |
| --- | --- | --- |
| Audit | HANDOFF, current root/route/owner models, issues and parallel PR boundaries | Source audit saved |
| Visual system | R01 vectors, canonical tokens, semantics, screen/state catalog | Implemented; 73 SVGs, vector PDF and deterministic generator checks |
| Native Exoboot | Destination-size vector renderer, five roots, Home brand, Zephyr4 view | Reviewed, host fixture and ARM build passed |
| Desktop | Shared D2D renderer, Companion adaptation, native Connect | Implemented and reviewed; exact desktop evidence recorded separately |
| Web | Route projection, responsive shell, safe Inspector, drawer, dialogs/graphs/localization | Implemented; 23 Chromium, 3 protocol and 11 HTTP checks passed |
| Exodus | Reuse pinned existing shell and shared visual primitives in separate branch | Implemented; host/NRO validation passed; PR428 open |
| R20 | Independent source review and frozen build-input manifest | Completed per executable source scope before its build |
| R21 | Reproducible isolated server builds after R20 | Nyx passed; Companion and Exodus independently reproduced; Connect receipts separate |
| R22 | Isolated Windows tests, DPI/focus/tray and actual screenshots | Companion executed offline; final scope/limits in desktop receipts |
| R23 | Physical Switch/OS visual and functional acceptance | Not run; no firmware deployment authorized here |
| R24 | Review PRs, source/resources/binaries, exact verification and remaining limits | In progress |

No global navigation rewrite, firmware backend import, forced filesystem remount
or change to other active worktrees is part of this lane.
