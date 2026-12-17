# Reproducing the visual implementation

Run these steps in an isolated server checkout. Generated art and documentation
can be checked without compiling an application. Native builds require a completed
source review for the exact input digest. Historical build logs are not approval
for a different source revision.

## Canonical resources

From the Exoboot repository root:

```sh
python3 tools/design/generate_design.py --check
python3 tools/design/compile_vectors.py --check
python3 tools/design/presentation_header.py --check
python3 tools/design/render_screens.py
```

Omit `--check` to regenerate changed source models before review. The screen
generator verifies its Connect state inventory against the actual enum. Review
the resulting diff and repeat the checks. The PDF review book is generated with
`python3 tools/design/export_catalog.py`; its development-only dependencies are
ReportLab and PyMuPDF. No such interpreter/library ships in a Windows application.

## Web and native presentation fixtures

```sh
node --check tools/exoboot/web/navigation.js
node --check tools/exoboot/web/console.js
node --check tools/exoboot/web/telemetry.js
node tests/exoboot_web_console.test.cjs
python3 -B -m unittest discover -s tests -p test_meapi_http.py
python3 -B tests/exoboot_visual_browser.py --browser /absolute/path/to/chromium --evidence /absolute/path/to/results
```

The browser test starts a synthetic gateway and its own temporary browser profile.
It requires the Python WebSocket client and Chromium runtime libraries. It does
not connect USB or authenticate to a real device. The review run used Chromium
156.0.8078.149 extracted into the private server directory, with DejaVu Sans as
the explicit server fallback for Inter/Segoe UI.

The portable native fixture is `tests/test_exoboot_visual_r02.c`, linked with
`design/exoboot-ui-r02/native/vector_cache.c` and `zephyr_view.c`. It exercises
bounded vector rasterization/cache behavior and actual Zephyr registry projection.
See the saved native-fixture command/receipt; a passing host fixture does not
establish Switch frame rate, display output or input timing.

## Nyx target

`review/R20_NATIVE.json` lists every reviewed changed input and its required
dependencies. Verify those SHA-256 values before configuring/building. The
record's pre-build `compile_run` and `tests_run` fields deliberately describe the
review moment; actual later results are separate receipts.

Use the pinned devkitARM environment from the existing project. The review build
used the existing private `devkitpro-20260610` extraction, `SOURCE_DATE_EPOCH=1797120000`
and two jobs:

```sh
export EXO_SDK_ROOT=/absolute/path/to/private/devkitpro-20260610
export DEVKITPRO="$EXO_SDK_ROOT/opt/devkitpro"
export DEVKITARM="$DEVKITPRO/devkitARM"
export PATH="$DEVKITARM/bin:$EXO_SDK_ROOT/usr/bin:$PATH"
export SOURCE_DATE_EPOCH=1797120000
export LC_ALL=C.UTF-8
"$EXO_SDK_ROOT/usr/bin/make" -C nyx -j2 NYXECHO=echo EXOBOOT_LINK_MAPS=1 all
```

This builds `output/nyx.bin`. It does not install it. The standard link layout
and existing compiler warnings remain visible in the complete build log.

## Windows clients

Companion retains its `DEPENDENCIES.lock.json`, `scripts/bootstrap_server.py`,
`scripts/review_gate.py` and `scripts/build_server.sh`. The lock pins llvm-mingw
20261117, CMake 3.31.12, Ninja 1.13.2 and WebView2 SDK 1.0.3179.45 with checksums.
From the Companion source root, after the R20 input check:

```sh
python3 scripts/review_gate.py --check
EXO_DEPS=/absolute/path/to/private/deps sh scripts/build_server.sh
```

Two separate clean source/build directories produced byte-identical R02 output.
The output is a Windows x64 EXE with the existing static WebView2 loader; an
installed WebView2 Runtime is needed for the embedded WebView. Qt, Electron,
Node.js, Python and a compiler are not dependencies of the delivered application.

Connect has its own CMake project, reviewed digest and MinGW toolchain in
`tools/exoboot/connect`. Its README records the exact CMake options and its
`review/` directory contains the build commands/receipts. The source-review
switch must only be set after checking the recorded reviewed inputs.

For initial Windows review, use the explicit isolated modes:

```text
ExobootCompanion.exe --offline --offline-profile VisualR02
ExobootConnect.exe --offline
```

The Companion review mode uses a separate profile. Do not invoke its inherited
Open IPMI action against a live gateway during offline qualification. Connect's
offline mode does not enumerate USB metadata, poll the network, load owner
preferences, register autostart, open a browser or create a tray icon.

## Exodus

The separate EXODUSx1 frontend PR preserves its original source ancestry and
pinned UI donor. `docs/visual-r02/BUILD_VALIDATION.md` records the private host
sysroot, pinned devkitA64 image, host fixtures and the stock two-directory
`verify-repro.sh` run. The NRO output was not executed on physical hardware.
