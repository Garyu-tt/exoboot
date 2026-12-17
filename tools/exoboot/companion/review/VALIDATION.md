# Validation evidence

Date: 2026-12-17. This file records actual outcomes, not planned acceptance.

## Source review and chronology

The initial R20 digest was recorded only after implementation and four source
reviews. The first compiler invocation followed that gate. Initial compile
findings and their reviewed corrections are recorded in `R20_REVIEW.md`.
The build guard remains enabled and every changed source digest is checked
before a subsequent build.

## Portable parser/codec execution

The actual C++ protocol and archive implementations were compiled on the
development executor with GCC, AddressSanitizer and UndefinedBehaviorSanitizer.
Both test processes exited with code 0:

| Executable | Actual output |
|---|---|
| Protocol tests | `MEAPI protocol: 598 checks passed` |
| Package tests | `PASS: 4 accepted, 12 rejected, 512 boundary cases; SHA256 vector` |

No AddressSanitizer or UBSan diagnostic was emitted. LeakSanitizer is unavailable
under this executor's ptrace environment, so leak detection was explicitly
disabled for the rerun; no leak-test pass is claimed. This is offline synthetic
input coverage, not a physical-device or full-system fuzzing claim.

Raw execution evidence: `NATIVE_TEST_RESULTS.json`. On Linux only, the package
test links OpenSSL for SHA-256; the production Windows code uses Windows BCrypt.
No OpenSSL dependency is added to the Windows application.

## Windows execution

The same authored tests were cross-compiled by the pinned MinGW toolchain and
actually executed on the paired Windows 11 x64 laptop through Desktop Bridge.
Both returned code 0 with the same 598 protocol checks and 4/12/512 package
results. The Windows package test exercises the production BCrypt path.

Windows binary hashes, host information, command outputs and detailed GUI
acceptance status are recorded in `WINDOWS_VALIDATION.md` and `windows/`.
No compiler, SDK or heavy dependency was installed on the laptop.

## Scope not established by these tests

The tests use synthetic, explicitly nonbootable data. They do not open USB,
authenticate a console, stage an update, reboot hardware or validate rollback.
An unavailable firmware feature is not counted as a passed feature test.
Final application build, GUI observations and reproducibility evidence are
added below only after those actions finish.
