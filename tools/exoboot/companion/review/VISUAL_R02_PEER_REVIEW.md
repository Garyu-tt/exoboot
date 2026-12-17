# Companion R02 independent source review

Desktop-services lane reviewed the visual adapter independently in
`exoboot-companion-visual-r02`, starting with `src/ui.cpp` SHA-256
`ed7fd6b778d9347e4aa9ac0ee39925777de8d87c26b27cbd523e2d773672478f`.
This is source-only evidence: no application/test compilation, Windows process,
gateway or device action was run. The reviewer did not edit product source.

## Findings sent to the author before R20

1. **Subclass admission:** `add_control` did not install `child_procedure` on
   Combo/Slider controls, leaving their new Combo paint and loss-of-focus edit
   cancellation branches unreachable. Add those two kinds to admission.
2. **Pending controller choice:** snapshot synchronization could overwrite the
   unconfirmed Theme/Language selector, or a parameter control, during gamepad
   edit. Preserve an active draft; cancel explicitly before rebuilding its list
   or changing the relevant session/owner version.
3. **Header Tab reachability:** the custom Tab cycle included only four old
   caption controls, skipping the new Zephyr/radio/IPMI/status header controls.
   Include their native controls in the actual keyboard cycle.
4. **Target recovery:** release the control DC target/brush after failed BindDC,
   so the next draw can recreate it rather than repeat the same failing bind.

These are scoped presentation corrections. The subsequent author patch was
independently re-read at `src/ui.cpp` SHA-256
`db40e8a8ecb2d69e749383a7d88010baf9336b4118b4dc1e24b5cbfe0f397528`.
**All four findings are closed by source inspection.** Combo/Slider subclass
admission is present; irrelevant snapshots preserve temporary selection while
session/owner-version/value/list/locale replacement cancels before repopulation;
the actual Tab cycle includes the new header controls; a failed BindDC releases
the control target/brush. Explicit read, preview, route and shade transitions
cancel a temporary edit without dispatching its unconfirmed value. No executable
or physical input was used to reach this source-review conclusion.

## Other inspected paths

The shared D2D painter was previously peer-reviewed: immutable geometry has a
factory lifetime, per-draw placement restores transform/brush color, and failed
preparation clears partial cache entries. Companion owns its DC target/brush,
rebinds each native HDC, keeps frame and control targets separate and releases
target-dependent resources on reset. Native BUTTON roles remain native; Combo
options retain the platform selection control and accessible string contents.

Root focus/hover changes local presentation; middle-row preview updates the
Inspector without invoking a backend action. Root routes have no feature owner
read to dispatch. Existing dirty theme/parameter drafts are retained when no
feature is current, and actual writes still use the displayed owner revision
and separate explicit Apply. A real session/Guest transition remains a validity
boundary. Existing archive-risk, install, key and Guest command gates were read
and were not replaced by visual state.

The four-section Zephyr shade preserves the router/editor underneath, hides the
WebView, disables obscured controls and uses a separate native focus cycle.
Its widgets use existing observations, with unavailable state explicit. Closing
the shade restores a still-visible/enabled focus identity; no underlying action
is synthesized. Open controls is an explicit action routed through the existing
catalog. The route alias opens the shade without making a second theme/session
owner or claiming an OS runtime is running.

Minimum-height, actual DPI, native owner-draw dropdown appearance, gamepad input,
pointer/focus behavior, frame timing and screen-reader acceptance still require
runtime evidence after the source gate. Source inspection alone is insufficient.

## QA boundary outside this visual diff

The inherited Companion `OpenIpmi` path allows explicit loopback WebView
navigation even in offline mode. The review did not change this pre-existing
backend behavior. Bounded visual offline QA must not invoke it against a live
gateway. This differs from new Connect's strict offline mode, which blocks all
network/tray/browser paths; the two test plans must not be conflated.
