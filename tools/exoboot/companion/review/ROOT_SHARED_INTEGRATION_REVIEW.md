# Root independent shared-interface review

Date: 2026-12-17. This is source inspection of the isolated integration. It is
not a hardware acceptance report. Aggregate R20 is recorded only after the
remaining native-route/gateway integration is frozen and reread.

## Scope independently read

- Common `core.c`, `theme.c`, `wire.c`, declarations, catalogs and targeted
  regression source after the shared-core review corrections.
- The Zephyr adapter and unchanged original R07/R08 headers, resolver-lifetime
  and composition-overlap corrections; firmware MA_INTERFACE dispatch and its
  isolated management-lane fixture.
- Desktop registry/router integration, version-bound editor controls, theme
  projection, keyboard/gamepad/window lifecycle and the two corrected UI cases.
- Native owner/configuration hooks, setup callback adapter, gateway queue,
  exact-origin POST boundary and browser replica as dependencies. Their final
  frozen delta and actual Nyx route binding receive a separate final addendum.

## Shared-core corrections

Registry admission resolves the combined existing/candidate graph before any
descriptor is installed. Parent/context consistency and direct SECTION children
enforce the five-root boundary. Missing alias targets, multi-hop aliases that
cycle, parent cycles and nested/spoofed contexts are rejected transactionally.
Alias navigation resolves a canonical view and uses its remembered context;
history is bounded and does not allocate another shell. Serialization records
canonical route identities, current selection, scroll and history; removed
module views do not resurrect providers or runtime state.

The theme owner preserves one saved/live/previous configuration under one
serialized owner. Preview is transient; Save/Restore call persistence before
publishing success. An editor owns one origin/transaction with a bounded lease.
The event ring and dedup cache are bounded. The replica rejects changes to
meaningful fields at an unchanged version and accepts only the actual owner
state transitions. A valid no-op Preview still advances the owner revision;
the event may have an empty difference mask. Lease-expiration Cancel preserves
the saved revision and does not persist anything. A replica cannot infer the
owner's private previous-theme availability and does not attempt to do so.

The EVENTS handler now checks cursor, permission and complete response capacity
before touching a lease. Mutation handlers reserve room before invoking an
owner. Provider changes execute once; invalid success metadata is rejected
without trying to undo or replay an already called owner. Exact wire length,
field count, IDs, scalar types and text bounds are retained.

The canonical thirteen source files were copied into the isolated firmware
mirror after rereading the corrections. A subsequent read-only comparison
verified all bytes; `SHARED_SOURCE_IDENTITY.json` records their hashes. This is
one maintained implementation compiled by different environments, not parallel
independent hardware-setting implementations.

## Zephyr and native dispatch

The adapter projects original static module descriptors into registered routes
or features. It retains stable registered IDs rather than transient resolver
buffers. Its composition wrapper checks the original input descriptor's
overlap with output before the original IRIS composition. The compact detail
view does not move hidden sibling selections. The canonical adapter and its
firmware mirror are identical.

The new `0x21e` command is routed only through the existing management/admin
boundary. The added link condition does not grant authentication: the existing
generation, nonce and HMAC checks remain before the native interface callback.
Wrong lane, short body, absent callback and unknown opcode retain denial/error
behavior. The laboratory negative fixture no longer uses READ+1, which became
the real telemetry opcode; it uses the next unassigned extension value.

The original runtime explicitly supplies portable lifecycle/capability and CPU
composition contracts. This review found no production running-OS frame/input/
service binding in those sources. The executable synthetic host is useful
integration evidence after execution; it is not an installed console overlay.

## Desktop findings corrected and reread

1. **Draft consumption on a foreign revision.** A newer owner revision alone
   could clear an edit, including a conflicting foreign edit. Native controls
   now retain their shown CAS version and draft until a correlated own-write
   receipt advances in the same host session. Rejected/idle updates clear the
   pending flag while preserving the draft. Draft edition counters protect input
   typed after submission. A successful same-value scalar write is handled even
   when the owner revision does not change.
2. **Custom title-strip hit testing.** A full-strip HTCAPTION result could swallow
   physical button clicks. WM_NCHITTEST now excludes visible child controls
   before returning HTCAPTION, including a disabled Back button. Native resizing
   and system-menu behavior remain. A later Windows check must exercise actual
   pointer clicks; UIA Invoke alone does not prove this hit-test behavior.

The service/transport author's changes were independently reviewed by the UI
agent. That report (`SERVICE_INTEGRATION_PEER_REVIEW.md`) records two additional
closed findings: a USB-removal error after a submitted mutation must be
indeterminate, and an accepted theme event must correlate with the exact
submitted operation before consuming a draft. Root implemented those fixes;
the independent reviewer reread them. The build/root-header/mirror delta has its
own `BUILD_INTEGRATION_PEER_REVIEW.md`.

## Final gateway and browser addendum

Root independently read the final WinHTTP exchange, its loopback fixture,
Python broker admission/dispatch, exact-origin HTTP handler, and browser wire
decoder/theme projection. The old host session could otherwise enqueue an
intent after the USB worker reconnected. The corrected protocol requires the
observed `X-Exoboot-Gateway-Epoch` on every request after the first PROBE. The
broker compares it while holding the queue lock before admission. A stale
epoch returns 409/not-sent; it cannot consume an authenticated USB sequence.
WinHTTP and the browser bind successful replies to the same observed epoch.
An unverified mutation receipt retires the client as indeterminate instead of
being replayed. Missing/malformed epoch and changed epoch are separately
classified for reads. A verified owner conflict preserves the transport and
the other editor's value.

The browser is a read-only projection of the same owner. Its codec bounds the
body at 480 bytes, checks the capability bit as well as field masks, and rejects
same-version changes and impossible preview/save/cancel transitions. Rendering
changes existing CSS properties and graph colors without recreating the KVM
view. The negative capability fixtures were independently reread by the shared
core reviewer after their author corrected the missing EXUI_CAP_THEME check.

The native Windows transport fixture uses a private ephemeral loopback socket,
the production WinHTTP client and the actual common wire encoder with a clearly
synthetic owner. Both read and write faults check request counts to detect
replay; a dropped write receipt is injected only after the owner actually
changes. Socket operations and worker lifetime are bounded, and cleanup joins
the owned worker. This inspection does not count as a passing runtime test.

## Final native navigation addendum

Root independently reread the frozen native presenter and the changed Nyx
hooks. It consumes the owner's existing registry/router/access rather than
creating a second instance. Five reusable left roots and five reusable middle
rows project the canonical catalog. Back is in the compact status strip.
Touch scrolling retires an active drag before a reused row changes identity.
The original native tabs 0..16, boot/tools/USB callbacks and confirmation paths
remain. A generic unavailable/observed detail is a sibling viewport, not an
extra native tab. Allocation failure removes only owned presentation objects
before the caller restores its original sidebar.

Closed native findings: Boolean/enum/text observations no longer pass unbounded
strings through a fixed formatter; signed 64-bit numbers retain their value;
unit text is bounded. Scroll offsets are nonnegative. The tab-load callback
updates the router and defers rendering until the existing LVGL transition has
committed, avoiding nested set-tab reentrancy. Long generic descriptions flow
above the observation and action. Palette invalidation preserves current scroll
and restores the original 1040-pixel logical width of retained native forms.

The narrowed detail viewport exposed a further concrete gamepad reachability
issue: the old D-pad helper revealed offscreen children vertically only. The
correction adds horizontal reveal solely inside the current right viewport,
retaining original ancestor clipping, live-hit checks, rejection rollback,
left-stick behavior and held-confirm/modal guards. It does not synthesize an
action. A later physical check is still required for actual Joy-Con behavior.

A final independent lifecycle pass found that LVGL deletes a window's children
before its CLEANUP signal. Theme cancellation in that signal could synchronously
render while the dying window was still in `exo_details`, exposing freed content.
The corrected handler captures its original signal/back pointers and removes the
dying registry entry and `close_btn` before any owner cleanup callback. Root read
the actual LVGL deletion order, theme finish/tick chain and corrected handler.
The order of the existing cleanup callbacks and original signal call is retained.

Final source hashes inspected:

```text
e58a067c51199f765c28558a7da580732dc2e9ba54168909808939dbaf015d78  nyx/nyx_gui/frontend/gui.c
b0b6cc91bcc92e2abd485f506e929c2b6cfad8a83d85fa6859cd01f200dd2b8e  nyx/nyx_gui/frontend/shared_navigation.c
5c7fa2cf37d12c45b2919b929f1e42a3a5dc030ddcf024db5e911ae8175cc4c1  nyx/nyx_gui/frontend/shared_navigation.h
```

The bounded Windows runner was also read independently: exact manifest hashes,
owned QA paths, one known suite per call, asynchronous stdout/stderr drainage,
bounded waits and path/PID/start-time checks before child cleanup. The synthetic
host remains a finite compositor fixture. No open source blocker remains in
these reviewed deltas; execution and physical qualification are separate.

## Execution and acceptance limits

No compiler or test executable was started by this source review. Firmware,
WinHTTP runtime, Windows rendering, physical USB/KVM behavior and theme latency
require the separate execution receipts. Original telemetry values, missing
charge percentage and the manual update boundary retain their documented
meanings. No new command/capability is inferred from the owner's report that the
console was already flashed. No automatic physical flash or reboot is approved
by this document.
