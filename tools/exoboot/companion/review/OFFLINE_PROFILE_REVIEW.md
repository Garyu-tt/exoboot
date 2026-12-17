# Offline profile isolation delta review

Date: 2026-12-17 (Europe/Kyiv). Reviewer: `firmware_contracts`.

Baseline: `aacd110e5568bb3394400ca0c6be5df5a5b0d63b`. Reviewed the working-tree delta in `src/main.cpp`, `src/services.cpp`, `src/platform.cpp`, `include/companion/platform.hpp` and the two autostart-guard changes in `src/ui.cpp`. Root independently read the platform/UI portions. This reviewer made no implementation change.

## Decision

**PASS: acceptable for the next isolated preview build after the complete project digest. No unresolved blocker found in this delta.** No build, CMake probe, Windows launch or physical-device action was performed for this source review. `git diff --check` completed without errors. Windows behavior remains to be observed in R22.

## Reviewed guarantees

- `--offline-profile` requires one nonempty name and `--offline`; repeated profile options and a missing value are rejected. Configuration occurs before constructing `AppServices`, hence before settings, journal or WebView data-directory access. Ordinary launches retain the existing profile.
- `ConfigureOfflineProfile` accepts only 1–64 ASCII letters, digits and hyphens. The resulting name is appended to the fixed `ExobootCompanion-QA-` leaf below Windows LocalAppData. Callers cannot provide a free path, separator, traversal, drive, stream or Unicode alias.
- The name is copied into process-owned storage under a mutex. `DataDirectory` takes its own owned leaf snapshot and marks configuration immutable before any subsequent allocation/known-folder/filesystem operation can fail. No string view escapes the lock, and no profile switch is possible after the first directory call.
- The existing directory validation remains in force: the leaf must be a directory and must not be a reparse point. This is scoped application-profile selection, not a claim of adversarial filesystem race protection.
- Settings, logs and WebView user data all obtain their base through `DataDirectory`, so this process's QA profile is separate from the already-running old preview's ordinary profile. The current offline service still skips device enumeration/open/reconnect and key loading; the new profile feature does not weaken those guards.
- Offline `SetAutostart` now returns at the service boundary before the registry-writing implementation. The UI disables the autostart checkbox and rejects its command in offline mode. Existing registry state may still be read for display; this change does not silently modify another process's startup setting.
- No extra firmware opcode, retry, console mutation, profile cleanup or process termination is introduced. An independently running preview must not be closed or repurposed for QA.

## Execution boundary

Use the next explicitly supplied EXE/hash, not the transferred-but-unexecuted build05. Launch with `--offline --offline-profile visual-20261217-3eb8805d`; verify the distinct profile and retain PID/start-time/path/HWND ownership for every UI operation. Final RU/Dark preferences apply only to the QA profile. Do not rewrite the ordinary profile or force the global autostart setting off if another operator has enabled it.

The sibling profile's source isolation is established by this review; actual creation, persistence and separation require the upcoming Windows run. No result is inferred for live USB, real theme synchronization or physical-console acceptance.

## Exact source fingerprints

The SHA-256 table below identifies the accepted working-tree source.

| File | SHA-256 |
| --- | --- |
| `src/main.cpp` | `551c9d24f94d951e38843c423739cca302f5267171ec675a582339eb96107738` |
| `src/services.cpp` | `422075733e88f68642e2d984913afca98fb57ac6a40acb02c67e3f7d1d8d6933` |
| `include/companion/platform.hpp` | `56cdea73fbec34c3ffd2b86a6627421b9177b9234ca0c821709bb67a1c16e5b7` |
| `src/platform.cpp` | `0420ce029900a4753d90bb07fb13f2c193b2d9f9a32caa4cf2244c0faa4e1c62` |
| `src/ui.cpp` | `f3772eb0d9c0feb9ed62a2ec2f2f6b6f11a3c50b346d69653dce2eea7349e15c` |
