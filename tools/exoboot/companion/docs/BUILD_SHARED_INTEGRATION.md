# Reproducing the shared-interface integration

The deliverable contains two source trees: the Windows Companion and the
isolated Exoboot integration based on merge `575b521debadb94074cf71643db8207a4ccdf3e0`.
The canonical common implementation is `shared/exo_ui` in Companion. Its thirteen
files must match `exoboot/interface` in the firmware tree exactly. The source
receipts record the actual revisions and file hashes used for each build.

## Windows x64 on Linux

Use a private writable project directory. Nothing needs to be installed on the
owner's Windows laptop. `DEPENDENCIES.lock.json` and the bootstrap script pin the
LLVM-MinGW UCRT, CMake, Ninja and WebView2 inputs and verify their hashes. Python
is a server build helper only, not an application dependency.

After source review has been completed and recorded, run:

```sh
python3 scripts/review_gate.py --check
EXO_DEPS=/absolute/path/to/private/deps sh scripts/build_server.sh
```

The CMake gate runs before `project()` and compiler-identification probes.
`SOURCE_DATE_EPOCH=1797120000`, deterministic PE timestamps, static application
libraries and source-path mapping are set by the checked-in build scripts.
Use a second fresh source directory for the independent reproducibility build;
compare the final `dist/ExobootCompanion.exe` hashes. Do not copy a previous build
directory or its object files into that second directory.

The executable embeds the pinned WebView2 loader. The supported Windows
WebView2 runtime remains an external system component. The application does not
embed Qt, Electron, Node.js or Python.

The build also produces six offline test executables and the separately marked
synthetic Zephyr host. `scripts/generate_test_fixtures.py` generates nonbootable
ZIP parser fixtures. Execute the Windows tests only in the owned QA directory;
launch the GUI with a separate `--offline --offline-profile <unique-name>`.
The synthetic host requires `--synthetic-host` and finite stdin ending in `quit`.
Its compositor fixture is not a running Switch OS or production visual test.

## Isolated Nyx source build

`scripts/bootstrap_firmware_tools.py` extracts only the ARM toolchain and GNU make
from the pinned official `devkitpro/devkitarm:20260610` AMD64 image layers. It
verifies the complete layer sizes and SHA-256 values before extraction, does not
invoke a compiler and does not install packages globally. `EXTRACTION.json`
records the extracted tool paths. The helper's `--help` documents its destination
argument.

First compare the source mirrors without changing either tree:

```sh
python3 scripts/sync_shared_core.py --exoboot-tree /absolute/path/to/exoboot-integration
```

After the source review includes that exact firmware tree, run the original Nyx
Makefile with the private tool paths. For the extraction layout used here:

```sh
export DEVKITPRO=/absolute/path/to/private/deps/devkitpro-20260610/opt/devkitpro
export DEVKITARM="$DEVKITPRO/devkitARM"
export PATH="$DEVKITARM/bin:/absolute/path/to/private/deps/devkitpro-20260610/usr/bin:$PATH"
export SOURCE_DATE_EPOCH=1797120000
make -C /absolute/path/to/exoboot-integration/nyx -j2 NYXECHO=echo EXOBOOT_LINK_MAPS=1
```

This produces a local `output/nyx.bin` and a link map. No payload upload,
boot-slot activation, flash, reboot or trial confirmation is part of the build.
It must not be treated as a hardware-qualified update package. No lab watchdog,
profile-7 or profile-14 trial flags are enabled by these commands.

## Qualification records

`review/R20_REVIEW.md` and `review/R20.json` identify the approved source content.
Later server and Windows receipts identify actual compiled and executed bytes.
Source inspection, compilation, offline execution and physical acceptance are
separate facts. The owner's report that the console was already flashed does
not establish that the new negotiated shared-interface extension is installed.
