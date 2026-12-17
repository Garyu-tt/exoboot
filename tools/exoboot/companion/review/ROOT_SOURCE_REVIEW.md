# R20 independent review: application services, package parser and build scripts

Review date: 2026-12-17 (Europe/Kyiv user context).

Reviewer: `firmware_contracts` agent. The root agent authored and applied fixes to the reviewed application/build files. This reviewer did not modify those implementation files.

## Decision

**Acceptable for the first isolated preview build after the fixes listed below.** The relevant fixes were read back from the shared source tree. No unresolved P1 or P2 blocker was found in this review's scope. The overall R20 gate still needs the separate backend, platform/WebView and UI reviews and a digest of the final source tree.

This is a pre-build source review. No compiler, CMake configuration, Windows executable, USB request, firmware installation or physical-console test was run by this reviewer. Passing source review does not establish Windows ABI compatibility, runtime correctness, device compatibility or the requested 60-second recovery guarantee.

## Scope and method

Read in full:

- `src/services.cpp`, `src/package.cpp`, `src/main.cpp`.
- `scripts/bootstrap_server.py`, `scripts/generate_test_fixtures.py`, `scripts/review_gate.py`, `scripts/build_server.sh`.
- `tests/package_tests.cpp`, `CMakeLists.txt`, `cmake/windows-x64.cmake`, `DEPENDENCIES.lock.json`.

Read as integration context: `include/companion/services.hpp`, `include/companion/package.hpp`, `include/companion/ui_model.hpp`, `include/companion/ui.hpp`, the `DeviceClient` implementation/API, WebView lifetime/callback cleanup, platform key lifetime and settings interfaces, and resource/build inputs.

The archive contract was compared directly with `tools/package_exoboot_test.py` in `Garyu-tt/exoboot` at `fbf9cde4ddf26039fd1df3af3aa38d9f5fca9781`. The complete recursive tree for that commit had `truncated=false`; no `AGENTS.md` file, including case variants, was present anywhere in that tree. No firmware or parallel project was modified.

## Findings resolved before this decision

| Severity | Location | Finding and concrete resolution |
| --- | --- | --- |
| P1 | `src/services.cpp`, `run()` | The initial `platform::AdminKey` temporary lived across the worker's entire event loop, retaining the initial plaintext key even after local key removal or replacement. It now lives in a separate block before the loop, so its wiping destructor runs immediately after `DeviceClient::set_key`. The UI key state is also reconciled with `device_.has_key()` after loading. |
| P1 | `src/services.cpp`, `connect()` / `handle_device_error()` | The backend deliberately closes a session on firmware `FULL`, but the service originally only treated selected error enum values as disconnects. A `busy` or `unavailable` error could leave the UI saying Connected/Connecting with enabled queries. The service now includes `!device_.connected()` when deciding whether the session is lost and resets all device observations through `ClearDeviceSnapshot`. |
| P1 | `src/services.cpp`, connection and key transitions | Connecting another console or failing privileged authentication could retain A/B state from the previous console/key. The service now clears device observations at connection transitions and privileged observations at key import/removal and authentication failure. This prevents stale values being presented as evidence from the new session. |
| P1 | `CMakeLists.txt`, WebView2 include discovery | `find_path` with the toolchain's `CMAKE_FIND_ROOT_PATH_MODE_INCLUDE=ONLY` would re-root the external SDK path, preventing the configured SDK from being found. The root agent replaced it with an explicit include path and an `EXISTS` check. |
| P2 | `src/services.cpp`, constructor | An allocation failure in initial `dispatch()` after starting `std::thread` could destroy a joinable thread during failed construction and terminate the process. The initial discovery request is now queued before the worker starts. |
| P2 | `src/services.cpp`, teardown / `connect()` | `connect()` resets backend cancellation for a new session, so a shutdown racing with a dequeued connect could continue a full refresh sequence. The service now checks `stopping_` before connection work, immediately before the backend connect and immediately after it. A completed connection is immediately closed if shutdown has begun. The normal cancellation/IRP-drain limitations remain documented below. |
| P2 | `src/services.cpp`, operation journal | Appending and clearing the journal could open/write/truncate the same file concurrently. Both operations now use the same journal mutex; clearing also removes the rotated previous journal. |
| P2 | `src/services.cpp`, IPMI/Wi-Fi action mapping | The IPMI persistence path reused `SetWifiEndpoint`, mixing two independent UI settings. IPMI URL persistence now uses the queued `OpenIpmi` branch after explicit loopback validation, while `SetWifiEndpoint` only updates the Wi-Fi model field. |
| P2 | `scripts/build_server.sh`, checksum output | `SHA256SUMS.txt` originally contained an absolute server path, making downstream verification nonportable. The checksum is now generated inside a subshell rooted at `dist`, recording `ExobootCompanion.exe` as a relative filename. |
| P3 | `src/package.cpp`, `Sha256()` | Provider object size was used before checking its result, and an allocation failure could leak the algorithm handle. The object-size result is now checked before allocation and capped at 1 MiB. Algorithm and hash handles use RAII; hash destruction occurs before its backing object buffer and algorithm destruction occurs last. The final patch was read back and accepted. |

The CMake root-path behavior was checked against its primary documentation: [find_path](https://cmake.org/cmake/help/latest/command/find_path.html) and [CMAKE_FIND_ROOT_PATH_MODE_INCLUDE](https://cmake.org/cmake/help/latest/variable/CMAKE_FIND_ROOT_PATH_MODE_INCLUDE.html).

## Firmware integration and update boundary

- Normal requests pass through typed `DeviceClient` methods. The service layer has no generic opcode dispatcher or command console.
- Device work runs on one serial worker. UI snapshots and queue state use the shared mutex; rendering receives copies. The UI/WebView paths do not call blocking MEAPI methods.
- Periodic refresh uses read-only PING and STATUS. Explicit privileged refresh adds INFO and A/B status only when a key exists. QueryTelemetry additionally reads the real watchdog poll/overrun/maximum-duration counters. These observations do not claim an autonomous hardware recovery timer. INFO's implementation revision is not labeled as a firmware version.
- Queue size is bounded. Pending RefreshDevices and RefreshStatus requests are deduplicated. Other duplicate actions may execute serially; none of the exposed device actions writes persistent firmware state.
- The backend performs no request replay after a transport uncertainty or a `FULL` reply. Reconnection creates a new transport session; it does not replay an update or power command.
- Unsupported Wi-Fi discovery/control, trust/token pairing, boot profiles, files and modules remain capability-disabled with explicit firmware-dependency messages.
- `InstallUpdate` only records the dependency. It never invokes staging, activation, reboot, payload injection or a host-side rollback timer. `can_install_update` is never enabled. No production staging/activation method is available in the public device API.
- Archive validation does not open a device or extract files to disk. The parsed image is held in bounded process memory and discarded by the service after displaying integrity results. Both publisher authentication and hardware compatibility remain false.

The firmware has no qualified autonomous 60-second recovery contract. Its attempt journal and optional laboratory watchdog code are not substitutes. The preview-build decision does not waive this requirement or authorize installation on a physical Switch.

## ZIP parser review

The parser recognizes the four-file overlay actually emitted by the pinned firmware packer:

- `exoboot-payload.bin`
- `bootloader/sys/exoboot-nyx.bin`
- `README.txt`
- `SHA256SUMS.txt`

The reviewed implementation bounds both compressed archive size and total expanded size at 16 MiB before allocating member buffers. It checks EOCD and central-directory boundaries, exact member count/allowlist, duplicate names, disk number, supported flags/methods, regular-file metadata, local/central agreement, contiguous nonoverlapping local records and the exact compressed/expanded lengths returned by `puff`. All member CRC32 values and all three manifest SHA-256 values are checked. Absolute paths, traversal paths, extra files, symlinks, encrypted entries, data descriptors, malformed DEFLATE streams and size amplification beyond the cap do not have a route to file extraction.

Nyx is separately bounded at 160 bytes to 2 MiB, checked for its real `GCTC` marker and supported Native/Safe profile byte. A full lowercase source-commit field is required. These are structure/metadata checks, not a signed-publisher or device-compatibility guarantee; the service text preserves that distinction.

`ReadAndValidatePackage` opens the chosen archive once and reads a bounded snapshot into memory. It does not re-open a path later to install potentially different bytes.

The synthetic fixture generator and test source are internally consistent: four expected valid archives, twelve rejection archives, SHA-256's `abc` vector, monotonically reported progress and 512 small malformed buffers. The fixtures explicitly identify themselves as nonbootable test data. **These counts describe the authored cases, not executed results.**

## Lifecycle and build review

`main.cpp` initializes the UI thread as a COM STA, keeps services alive through the UI message loop, destroys them before `CoUninitialize`, and reports startup failures. The UI close callback closes WebView before its parent window is destroyed; WebView's close path clears its owner callback before pending asynchronous completion can outlive the service.

The service destructor clears pending requests, sets the stop flag, signals the condition variable and backend cancellation, joins the worker, then closes WebView. Backend OVERLAPPED cancellation drains outstanding I/O before its stack/event storage can be freed. A malfunctioning Windows driver can still delay cancellation completion; runtime shutdown qualification is required, and the source does not pretend to guarantee a hard shutdown bound in that case.

The dependency bootstrap uses pinned archive digests and a project-local destination. It does not install packages globally, invoke sudo, compile, remount filesystems or address other projects. Pinned tar archives use Python's data extraction filter. Python is tooling for the Linux build/test workflow; the Windows runtime is native C++ with Windows system libraries and the explicit WebView2 runtime dependency.

The build script checks the review digest before configuring or building. CMake also checks it before `project()` can trigger compiler-identification probes. The script targets Windows x64, limits build parallelism, uses fixed dependency versions, disables PE timestamp insertion and emits a PE inspection file and a portable executable checksum. These controls are source-reviewed; deterministic binary reproduction still needs actual post-gate builds.

## Nonblocking follow-up and remaining acceptance

- The poll metric was subsequently relabeled `USB poll (PING + STATUS)` (and its Russian equivalent), matching the measured complete refresh pair. The label change was read back and accepted.
- Windows cross-compilation, offline test execution, WebView2 runtime behavior, DPI/keyboard/tray acceptance, USB unplug/replug, real device authentication and physical-console behavior remain subsequent gates. No test outcome in this report claims those steps have occurred.

**Conclusion: the reviewed root-owned source is suitable for R21 preview compilation after these verified fixes, subject to the complete project's final R20 digest and the other reviewers' approvals. It is not a production or hardware-release approval.**
