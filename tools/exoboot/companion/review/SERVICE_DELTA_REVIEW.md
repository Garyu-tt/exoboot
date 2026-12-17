# Service delta review: offline acceptance and console-theme state

Review date: 2026-12-17, Europe/Kyiv user context.

Reviewer: `firmware_contracts`. Baseline commit: `547e76c97c7f42258879b864146da21504482dfa`. The reviewed changes are the working-tree delta against that commit. Root authored the offline/theme bridge; this reviewer applied the scoped corrections listed below with root's authorization. Root subsequently read back the full service/main/platform/settings delta, expressly accepted these corrections and reported no new issue before the final fingerprints were frozen.

## Decision

**Source pass for the service delta after the corrections below. No unresolved P1/P2 blocker was found in this scope. The source is acceptable for the next isolated Windows preview build once the other delta reviews and the final digest gate are complete.**

No compiler, CMake configuration, Windows executable, USB operation, firmware update or physical-console test was run during this delta review. This decision is not a Windows runtime or hardware-acceptance result. The initial Windows run and its unattributed connection observation remain documented separately in `WINDOWS_VALIDATION.md`.

## Exact reviewed source

SHA-256 values after the corrections were applied and read back:

| File | SHA-256 |
| --- | --- |
| `src/services.cpp` | `0887aeaf5eaf93970f48467c49f3269877d716936931522dc9debea280a4cd8c` |
| `src/main.cpp` | `57ac7cfe616cc9bef3b0a8c327eb160e9818a9b79e265ed4486b3f0f5886c762` |
| `src/platform.cpp` | `871bb83713f4ad1acb2698b9df28635ec27e4ec1e0898c1a69651f1e9768a8a0` |
| `include/companion/services.hpp` | `6781a361a0ca278c72024274b697a8df559d31361a93575138b0ba49ac57bac6` |
| `include/companion/platform.hpp` | `ff23f37a112804619cdf5eb904c450b341850bd6dc011789073aa1d33d508379` |
| `include/companion/ui_model.hpp` | `8bce9e91f62c1446c9a59358ceb1ed6221a12e97143f85d948d44036799fa7ee` |

Contract context: `docs/CONSOLE_THEME_CONTRACT.md`, SHA-256 `0d7c53fc3e1f697f3ffe6d92c61ebefffbde35882623ed2562e3efe06657a25c`, describes the pinned firmware at `fbf9cde4ddf26039fd1df3af3aa38d9f5fca9781`. Its future model is explicitly a proposal without an assigned opcode, capability bit or wire layout. `src/ui.cpp` was inspected specifically for the theme-application predicate and offline action availability; its complete changing implementation is covered by the separate UI delta review, not by the source hashes above.

## Findings and corrections

| Severity | Location | Finding and resolution |
| --- | --- | --- |
| P1, resolved | `src/services.cpp`, `execute()` | Initial offline mode skipped startup key loading but allowed queued `ImportPairingKey` to call `ImportAdminKey`, `LoadAdminKey` and `set_key`; `ClearPairingKey` could also delete saved credentials. An early service-layer guard now rejects both actions before any credential access. This does not depend on a disabled UI control. The UI owner also disabled their buttons and guarded dialog/dispatch paths; those specific lines were read back after the correction. |
| P2, resolved | `src/services.cpp`, key import | After a successful persisted-key replacement, a failed reload could leave the previous in-memory key and privileged observations active. Import now clears the backend key and privileged snapshot immediately after persistence succeeds, before attempting to load the newly saved key. A reload failure therefore leaves no previous authorization active. Import validation/persistence failure still preserves the existing key, as no successful replacement occurred. |
| P3, resolved | `src/services.cpp`, `update_theme_state()` | The disconnected note always named Obsidian even when Light or Follow Windows was selected. Both languages now state that the selected local appearance remains active. This remains correct without receiving any console theme. |
| Defensive invalidation, resolved | `src/services.cpp`, `ClearPrivilegedSnapshot()` | Palette and theme-note state now clear on key replacement/removal and authentication failure, as well as full connection loss. The status returns to Disabled, Disconnected or the current contract's Unsupported state. No old authenticated palette can remain eligible after an authorization change. Key transitions also rebuild the explanatory theme note. |

`git diff --check` completed with no output/errors after the corrections. This is a whitespace/source check, not compilation or execution.

## Offline invariant

`wWinMain` parses Windows arguments with `CommandLineToArgvW`, recognizes the exact `--offline` argument and passes an immutable process-mode flag into `AppServices`. The allocated argument vector is released through RAII. The flag is not a setting and cannot be changed by queued UI requests.

The following paths were traced in the source:

| Entry | Offline behavior |
| --- | --- |
| Constructor with saved `preferred_device` | Settings are read and preserved, but the preferred path is not copied into the active selection/reconnect path. No initial discovery action is queued. |
| Constructor key presence | `!offline_ && HasAdminKey()` short-circuits without reading the key file. |
| Worker startup | The entire `LoadAdminKey`/`set_key` block is skipped. |
| Idle worker | Both periodic device refresh and automatic enumeration/reconnect require `!offline_`. |
| Explicit Discover/Connect/Refresh | Each entry rejects offline mode before the first `enumerate`, device `connect`, PING or STATUS call. All storage, slot and telemetry reads pass through the guarded refresh entry first. |
| Credential actions | Import and clear return from the service guard before file access, DPAPI decryption, deletion or in-memory key loading. |
| Shutdown | Disconnect/clear-key only clean local handles and memory. The default `DeviceClient` constructor creates its cancellation event; it does not enumerate or open USB. |

All three `DeviceClient::enumerate()` call sites and the one backend `connect()` call in services are dominated by offline guards. `QueryCapabilities` may update dependency text in offline mode, but cannot open a connection. There is no hidden fallback transport or untyped opcode dispatch in this change.

Changing local appearance, language, reconnect preference, tray preference or the console-theme intent preserves `settings_.preferred_device`. The offline process never assigns an empty active selection back to that saved field. This is essential for safely testing with the profile created during the first run.

Offline mode is a native-console/credential isolation mode, not a general network sandbox or read-only profile mode. An explicitly requested, validated loopback WebView remains available for the separately authorized synthetic embedding test. Normal local settings and journal writes remain available. No live gateway or console page is authorized by this review.

## Theme authenticity and session lifetime

The production backend has no documented theme-read contract. `update_theme_state()` consequently emits only Disabled, Disconnected or Unsupported and always clears `console_palette`. Searches of the service implementation found no assignment of `Synced`/`Pending`, no constructed console palette, no use of `INFO.ui_route` as a theme identifier, and no new firmware opcode. The persisted synchronization checkbox records user intent only.

The settings reader/writer uses a strict `0`/`1` value for `sync_console_theme`, with a default of true for older settings files. The new dark default is applied only when theme is absent; an existing explicit `theme=system` still maps to `Theme::System` instead of being lost to the changed default.

A successful USB connection receives a fresh nonzero host `session_epoch`; zero is reserved for no usable session. The increment skips zero on unsigned wrap. Connection transitions and loss reset the epoch and palette before observations can be reused. Authentication failures and local key changes clear privileged palette state. Worker ownership serializes these transitions with all device operations.

`UiConsolePalette` matches the intended integration boundary: 14 RGB roles, light/dark intent, a name, a revision and a host-session association. It does not claim to be a firmware wire structure. The UI application predicate requires all of: user intent enabled, `Connected`, `Synced`, a present palette, a nonzero matching session epoch, 24-bit RGB values, no offline mode and no Windows high-contrast override. A purported Synced state that fails this predicate is displayed as unconfirmed, not as synchronization success.

These guards prepare a correct future receiver but do not implement genuine console theme synchronization. Before that feature can be enabled, a firmware-owned versioned/capability-negotiated read contract and a validating adapter must exist. Any future asynchronous adapter must also reject stale completions after connection or authorization changes; the current worker has no asynchronous theme retrieval to race with invalidation.

## Concurrency and teardown

The new immutable mode flag is initialized before any worker use. Constructor-only state initialization completes before the worker starts. Thereafter `settings_`, selected path, reconnect state and session counter are worker-owned; UI snapshots and the queue use the shared state mutex. Theme-state text is prepared outside `publish()` so the helper does not recursively take that mutex.

The new theme updates do not hold the state mutex while calling the backend or filesystem. The existing journal lock is taken only after state publication releases its mutex. Key invalidation runs on the same serial worker as key loading and privileged reads, preventing interleaving of old-key reads with the replacement path.

Shutdown retains the prior stop/cancel/join ordering and the checks around backend connection. No new retry of a request, firmware mutation, update staging or power action was introduced. The existing qualification boundary remains unchanged: archive integrity may be checked, but installation remains unavailable because autonomous 60-second recovery has not been provided/qualified by the firmware.

## Required next evidence

The peer reread of the scoped fixes is complete. After the complete project digest, build on the isolated Linux server. The next Windows run must use the newly hashed EXE with `--offline`, preserve the saved preferred path, leave the owner key untouched and validate the actual native title/button accessibility and revised navigation/theme UI. The earlier offline protocol/package test results remain valid for their unchanged source; they were not rerun or newly claimed here.
