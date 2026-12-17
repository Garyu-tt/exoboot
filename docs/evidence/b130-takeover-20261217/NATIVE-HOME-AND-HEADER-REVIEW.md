# Review of the final native Home and USB header deltas

Reviewer: root integrator, independent of the native Home author
(`extract_requirements`) and USB header author (`exoboot_b130_audit`).
Decision: APPROVE_SOURCE for host/cross-build verification. Physical GUI execution
is not established by this review.

The earlier reviewed source is `b6f26923c6f2076f4addf4db873c51f1ae32a96e`.
The first default ARM build of that source failed because `usbd.h` exposed the
new interface callback's `size_t` outside the lab-only branch that included
`stddef.h`. The include is now unconditional. No protocol, callback signature or
admission check changes. The failed/superseded build receipt is preserved.

The native shared navigation originally kept a narrow detail viewport even on
Home, although its existing dashboard content was wider. The final presentation
delta recognizes only canonical `exoboot/home`. It hides the hierarchy and gives
the tabs the combined hierarchy/detail rectangle. At 1280 pixels the workspace
starts at x=128 and is 1152 pixels wide; other routes restore the normal x=384,
896-pixel detail region. The canonical core, router, owner and registry are
unchanged.

Review traced initial attach, Home entry/exit, native tab callbacks, scroll
restore, hierarchy signals, root selection and focus ownership. Geometry changes
occur under the existing rendering guard, so tab notifications do not recursively
change the route. After LVGL resizes tabs, the original content width is restored
and current-route scroll is clamped by the existing restore function. Generic
views retain their normal geometry and are hidden while native Home is shown.
The returned detail bounds reflect the current layout for original native views.

Hidden hierarchy rows and Back are excluded from owned focus targets and
hierarchy scroll signals. Home has no actionable detail rows; Right from the
selected Home root stays on the root rather than targeting a hidden control.
Existing right-stick/touch scrolling remains available. Other routes keep their
prior navigation behavior. The native Home's content and telemetry callbacks are
unchanged.

The USB include fix was also independently accepted by `extract_requirements`.
Both source deltas pass `git diff --check`. They are outside all 113 Companion
product inputs: its reviewed digest remains
`4124d13b48326212d7f5c2c1c0830799cade93b43167cb04a34b84ad9d60f3ec`.
Companion builds at the earlier full-repository commit remain applicable to that
identical product subtree; final Nyx builds must use the new source commit.
