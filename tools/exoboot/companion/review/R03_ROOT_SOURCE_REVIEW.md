# R03 native source review — root approval

Date: 2026-12-17. Scope: three small desktop presentation fixes in the two files below.

The root reviewer read the complete delta and adjacent layout/focus, viewport, window-message and tray code before compaction. The independent desktop reviewer then read the same frozen delta and found no remaining source blocker. This receipt records that completed review; it is not a runtime test result.

- Connect: cap native device/history list viewport to the available body, so its own scroll container can be revealed completely. Preserve actions and list selection.
- Connect: anchor the tray menu to the actual application notification icon when Shell supplies a nonempty rectangle; otherwise retain the cursor fallback. No other application's icon or settings are touched.
- Companion: preserve the existing focused inspector control through resize/DPI layout, then use the existing scroll/focus helper only for eligible visible controls in the active app. Do not activate a route/action or reclaim focus from another application.

Source review: PASS. Existing R02 receipts and artifacts remain immutable. The independent receipt is PEER_REVIEW_DESKTOP.md (SHA-256 3ac947272fbcfbef66dca0d7dec614ade6606ff22694f57cc7f1aad1214752b7).

## Frozen source

- `tools/exoboot/connect/src/app.cpp`: `00b9f2345f019c2e4e03daafe2488c71c587c96292b50449afa84f8252058ed4`
- `tools/exoboot/companion/src/ui.cpp`: `cdb9c9c5629bf930b09451d6c1a0bac9eddbae81dab4f87bf56dad9ccb082216`

## Build authorization and required follow-up

After preparing and verifying fresh R20 manifests for these exact files and all other build inputs, the native agent may perform isolated reproducible Linux cross-builds with the existing SDKs. No build was performed to obtain this source-review verdict. Any further production delta needs review again before compilation.

Actual Windows qualification remains required: short-height list scrolling, focused inspector after narrowing/resizing, the final-binary popup regression, and tray interaction including keyboard anchor/exit. An absent or guarded tray target must be reported as untested. This approval does not qualify physical hardware, owner latency, firmware rollback, or OS overlay binding. No physical console action is authorized.
