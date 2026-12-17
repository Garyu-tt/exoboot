# Connect Visual R02 — final reviewed build and reproduction

The current ExobootConnect.exe is 1,470,976 bytes, SHA-256
`ba5804546a9bd42b3900e30f444229b8f6a08d9e82219d41a5ff36ca9dfcc851`.
Two separate clean build directories, attempts 05 and 06, produced identical
application and test executables. Earlier attempts 01–04 evidence
remains under `server-build/`; those hashes do not identify this final EXE.

## Source gate

- Application source: `f8ff8ee52e3f026f67bbae10dfe814e72a567ed38a5f7a66b81eb274263cc915`.
- R20 gate: `c12568163efe5cc3ed9a536cd20192498698df71a9074805ff0a19d5d93e88bb`.
- Exact 22-input freeze: `4ae7cc581b395e1779b0d04fbf53a746186bb1c23484f4714e0bb98d352e50b6`.

The runner verifies every frozen input and referenced source-review hash before
invoking CMake. Production changes after attempt02 are scoped to app.cpp: the
caption/native-dropdown correction. Actual Windows inspection found semantic
caption names missing from the native UIA provider and Escape closing the app
before an open ComboBox could cancel. The reviewed correction stores localized
action names in the real HWNDs, paints the same symbols separately, refreshes
names on resize/tray recreation, and lets the open native list consume Escape.
A subsequent actual Windows pass found a second interaction defect: every
two-second observer result rebound native selection and layout, closing the
open list. The final reviewed correction keeps the native draft alive through
these observations, defers only presentation, commits on native acceptance
after closure, and discards cancellation even when SELCHANGE follows CLOSEUP.
The observer, owner, transport, persistence implementation, state reducer and
core tests are unchanged. Only local UI commit timing changed.

## Executed builds

Both runs used the existing isolated LLVM-MinGW, CMake and Ninja dependencies on
mirbi-linux. No compiler/SDK was installed on the Windows laptop. Every configure
and compile step returned zero. Linker timestamps remain disabled. Complete
commands, compiler versions, output identities and logs are in
`server-build/attempt05-06/`. Each downloaded stage log matches its recorded SHA-256.

The first attempt03 launcher referenced a runner not copied into the isolated
source directory. Python exited before CMake or compilation. The missing reviewed
runner was copied and the failed launcher log retained as
`attempt03-launch-missing-runner.log`. It is not counted as a successful build.

The final test EXE is byte-identical to the 498-check executable actually run
on Windows during attempt02, SHA-256
`a378b709800d3ce25efddf1d404e60c05ba017244804496009949693b2c77008`.
No new core-test pass is inferred from compilation. Warnings are retained in
the logs; this is not a warning-free build claim.

## Runtime qualification

See `windows-r02/CONNECT_WINDOWS_QA.md` and its JSON receipt for the exact
qualification of each executable revision. For the final `ba580454…` EXE,
transfer identity, offline startup, window identity, responsiveness and initial
theme/language were verified. The physical popup regression stopped before its
first input because the left mouse button was already held; no final popup or
tray pass is claimed. Earlier GUI passes belong to their recorded historical
hashes. Normal tray/flyout, Windows notifications, high-contrast OS settings,
device discovery, live gateway behavior and physical-console acceptance remain
separate scenarios, with their actual status recorded in that receipt.
No build operation installs, flashes, reboots or configures a console.
