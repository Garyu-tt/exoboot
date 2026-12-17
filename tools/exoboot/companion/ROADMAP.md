# Exoboot Companion roadmap

Current target: 0.2.0 common-interface integration preview. Status distinguishes
saved implementation, source review, executed Windows checks and physical
acceptance. Earlier preview evidence remains in PROGRESS and review; it does not
automatically qualify this newer code.

| Stage | Scope | Current status |
|---|---|---|
| R00 | Inspect previous source archive | BLOCKED_INPUT — archive not located; no claim of verification |
| R01 | Win32/D2D/DWrite core | IMPLEMENTED; custom native chrome and device-loss fallback |
| R02 | Components and animation | IMPLEMENTED; shared descriptors, keyboard/XInput, reduced motion |
| R03 | Themes/icons/double-chevron logo | IMPLEMENTED with current Exoboot assets; common owner/replica theme extension; F09 physical qualification pending |
| R04 | Navigation/adaptive layout | IMPLEMENTED desktop three columns, five canonical roots and max five visible middle entries; Nyx adapter implemented and source-reviewed |
| R05 | Settings/localization | IMPLEMENTED RU/EN, local settings, common configuration/navigation serialization |
| R06 | Async serial operations | IMPLEMENTED; owner version checks, single USB owner, unknown-result handling |
| R07 | Notifications/history/tray | IMPLEMENTED; real operation history and UI notifications |
| R08 | WinUSB transport | IMPLEMENTED; hardware acceptance pending |
| R09 | MEAPI client port | IMPLEMENTED actual baseline commands, native updater and negotiated shared extension; hardware acceptance pending |
| R10 | Wi-Fi | BLOCKED_FIRMWARE F02; integration boundary present |
| R11 | Pairing | Existing-key import implemented; F03 blocks enrollment/tokens |
| R12 | Dashboard | Real fields only; v1 temperature/power/clock parser integrated; F07 retains missing percentage/semver |
| R13 | A/B updates | IMPLEMENTED native inactive-slot manual-risk path; urgent 0.1.1 verified separately; F01 autonomous recovery unqualified |
| R14 | Embedded IPMI | IMPLEMENTED WebView2; shared worker binary broker in source; compatible existing gateway required |
| R15 | Boot Manager | Original setup values reused through provider; F04 still blocks profile activation |
| R16 | File Manager | BLOCKED_FIRMWARE F05 |
| R17 | Diagnostics | IMPLEMENTED; measured USB duration, typed telemetry, logs/export and watchdog observations |
| R18 | Modules | Shared registration/Zephyr descriptor adapter implemented; F06 remote inventory/install missing |
| R19 | Component integration | Common C core and Zephyr adapter implemented; Nyx navigation/broker implemented and source-reviewed; F10 real OS binding missing |
| R20 | Source review | SOURCE_REVIEW_COMPLETE for 0.2.0; current digest recorded before compilation |
| R21 | Server Windows x64 build | R02 PASS; two clean directories, all eight EXEs byte-identical; exact receipts in review/R02-reproducibility.json |
| R22 | Windows execution/visual acceptance | R02 offline Windows run, six synthetic suites, real screenshots/input checks; exact scope and remaining target gaps in review |
| R23 | Physical Switch acceptance | NOT_RUN by agent; owner reports already flashed, exact installed revision pending |
| R24 | Optimization/release | INTEGRATION_PREVIEW_TARGET; final release depends on remaining owner APIs and physical acceptance |

The urgent manual-update request changes the former absolute installation gate,
not the physical recovery qualification. No automatic flash, reboot or trial
confirmation is part of the development process.
