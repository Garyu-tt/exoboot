# Guest mode service and integration review

Date: 2026-12-17 (Europe/Kyiv). Reviewer: `firmware_contracts`.

Baseline commit: `aacd110e5568bb3394400ca0c6be5df5a5b0d63b`. This review covers the subsequently added guest-mode service/settings/model delta and its agreement with the native UI. The separate `OFFLINE_PROFILE_REVIEW.md` covers the same working tree's profile-isolation change. Root authored services, the platform reviewer authored persistence, and the UI reviewer authored controls. This reviewer made no implementation change in this guest delta.

## Decision

**PASS for the next isolated preview build. No unresolved P1/P2 finding remains in this review's scope.** The final connection-admission/selection-commit change was read back after root declared services frozen. No compiler, configuration probe, Windows launch, console request or firmware operation was executed during this source review. `git diff --check` completed without errors.

## Checked behavior

| Boundary | Source result |
| --- | --- |
| Saved preference | `guest_mode` is a strict `0`/`1` setting, default false for a missing field. A settings load warning forces the session into guest mode, so a malformed preference cannot silently load an owner key through default fallback. |
| Startup | Guest startup skips saved active-device selection, `HasAdminKey`, `LoadAdminKey` and `set_key`. USB enumeration remains available outside immutable process offline mode; it does not connect automatically. |
| Explicit guest connection | Uses the existing WinUSB handshake and typed public PING/STATUS methods. Guest device selection is kept only in memory; neither `settings_.preferred_device` nor connection-triggered settings persistence receives that selection. |
| Reconnect | Automatic reconnect requires owner mode, no pending guest transition, enabled preference, a selected path and no manual disconnect. Entering or leaving guest mode clears the active path and requires an explicit new connection. |
| Privileged reads | INFO, A/B status and watchdog queries require owner mode, no pending guest transition and a key. Public status/telemetry remains available in guest mode; unsupported battery/temperature/version facts are not invented. |
| Credentials and startup | Queued key import/removal and autostart mutations are rejected when offline, in guest mode or during a guest transition. Explicit exit from guest mode can reload the saved key only when the process is not offline. |
| IPMI | UI-thread navigation rejects guest mode and pending transitions. Accepting a real mode change closes WebView on its owning thread and clears its ready/status state. The existing close implementation cancels pending callbacks and removes the owner callback, preventing the closed view from reasserting readiness. A previously queued URL-persistence request does not navigate or forward commands. |
| Local work | Appearance/language, package integrity validation and diagnostics export remain local operations. The installation path remains disabled and does not stage, flash, activate or reboot anything. |

The service consumes only the existing typed production device API. Guest mode adds no protocol command, generic opcode dispatcher, synthesized telemetry or fake capability.

## Queue and lifetime review

`SetGuestMode` arguments are checked before queueing. No-op requests in an already stable mode are ignored before cancellation; a full queue does not apply the requested change. For an accepted change, queue insertion and `guest_transition=true` occur under the same state mutex. Thus the immediate UI-thread IPMI guard can observe the pending restriction before the worker processes the mode change.

The UI thread closes its WebView and signals device cancellation without waiting for the backend mutex. The worker remains the sole owner of settings and device-session mutations. It disconnects, wipes the in-memory key, clears device/privileged/palette observations and the session epoch, clears active selection, then applies/persists the new mode. The transition latch is cleared only after the processed request and after scanning the remaining queue for additional mode changes; the inner error paths still reach this latch update.

New connection attempts reject an already pending transition. The final connection commit shares the admission mutex with guest intent: after HELLO, if shutdown or a mode transition was accepted, the new transport is disconnected without saving its selection. Otherwise selected path, owner-only preferred path, Connected state and fresh nonzero epoch are committed together. This prevents a mode-interrupted connection from becoming a remembered guest selection. Filesystem persistence remains outside the lock.

No new nested state/device lock cycle was found. Text preparation occurs outside the direct connection-commit lock. Queue/state operations use the existing mutex; the immutable offline flag remains independent of the persisted guest setting.

The transition indicator is a real boundary, not a promise to undo an operation that already completed. A request admitted before the mode change may complete before cancellation takes effect; the UI continues to show a changing/disabled state until the worker retires that session. The code does not claim instantaneous cancellation of a completed action. The exposed device methods in this preview are observational, and no firmware mutation or request replay is introduced.

## UI agreement and runtime boundary

The real checkbox is `kGuestMode` / control ID `2106` on Connections, bound to `UiState::guest_mode` and `UiAction::SetGuestMode`. `guest_transition` disables connection/query interaction while access changes. IPMI, key management, A/B query and autostart controls additionally honor guest restrictions; the WebView layout callback does not make a guest view visible. The UI explicitly describes public PING/STATUS access, unsaved selection, disabled reconnect and unavailable IPMI. Offline mode remains a stronger immutable process guard even when this checkbox changes.

R22 must verify checkbox labels/toggling/persistence and the visible restrictions using the isolated offline profile. It must not use a USB device to demonstrate guest behavior. The existing old preview process and its normal profile remain outside the test. Live guest MEAPI authentication isolation, real USB reconnect and hardware acceptance remain unexecuted.

## Source fingerprints

SHA-256 values read after the final service change:

| File | SHA-256 |
| --- | --- |
| `src/services.cpp` | `86cd904f013074b371e4689d6ffb3d7ca0c5d86735e82559adb2abaf780a83b2` |
| `src/main.cpp` | `551c9d24f94d951e38843c423739cca302f5267171ec675a582339eb96107738` |
| `src/platform.cpp` | `3190bf283d403e24ac5fa8321ac5f1cee831fc17d178ad96a0c6d6e2128ad1ff` |
| `include/companion/platform.hpp` | `0f454a3c531878b09d8b67622c437b3e08d50877a60f46a600f500f3d8b890b6` |
| `include/companion/ui_model.hpp` | `46a3a71410ea6ea55f61826d216e49b27f7168f66b5943e623ad048ac682d945` |
| `include/companion/services.hpp` | `6781a361a0ca278c72024274b697a8df559d31361a93575138b0ba49ac57bac6` |
| `src/ui.cpp` (integration context; complete UI review is separate) | `ed0b567983f848e7b039c1342a56ecd27db0c19a322f7bbd781d45d42ff21cd6` |
