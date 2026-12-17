# Connect R02 — server build and handoff

This additive record does not alter the frozen README, limitations, source
self-review or executable inputs. `source-freeze.json` is the immutable
pre-build snapshot; completed execution evidence is recorded here and in
`BUILD_MANIFEST.json`.

## Current reviewed build

The semantic-control revision built successfully on mirbi-linux in
`connect-r02/build/attempt02`, using the existing isolated LLVM-MinGW UCRT,
CMake 3.31.12 and Ninja. CMake configured C++20, Release, Windows x64 and the
reviewed native resource manifest. No global installation was performed.

| Evidence | Identity |
| --- | --- |
| `src/app.cpp` | `0237817a838c2aa90a2273ab8ffd393762a3d94ea71f18214dbbf907051db324` |
| 22-file source freeze | `0a81622592aa622320622cee0890f44de0c33cf5e6f524b7a0cbaf7db6783224` |
| R20 gate | `80b935604655c45bcbf00551ad7741709033fe692488a1c14e4239cb9a2ed2b4` |
| ExobootConnect.exe | 1,469,440 bytes; `c5d54ac09ee233f2939b84fa859e0ec314d1fa88ff1898aee70f553086e783c4` |
| ExobootConnectTests.exe | 1,511,424 bytes; `a378b709800d3ce25efddf1d404e60c05ba017244804496009949693b2c77008` |

Both artifacts are PE32+ x86-64. The main program has the Windows GUI
subsystem; the test program has the console subsystem. Import/header records
are in `server-build/attempt02/attempt02-pe-imports.log`. Dynamic-base,
high-entropy VA and NX compatibility flags are present. This is binary
inspection, not proof of successful Windows execution.

Seven nonblocking compiler warnings remain: five aggregate-initializer
warnings, one operator-parentheses warning and one `break` indentation
warning. The reported branches were read and no functional blocker was
identified. Cosmetic changes were not made after the reviewed freeze.

The original attempt01 source, executable, gate and logs are retained as
historical evidence. They do not qualify the later checkbox/combo painter.
Attempt02's tests EXE is byte-identical to attempt01's; its test checks use
an explicit checker and are not disabled by the Release `NDEBUG` setting.

## Reproduce on the isolated server

The exact argument arrays and tool banners are in
`server-build/attempt02/attempt02-result.json` and adjacent logs. The archived
runner is `server-build/attempt02/reproduce_server_build.py`. It checks all
22 input hashes, the freeze and all review hashes before compiler invocation.
It fails on a digest mismatch and refuses to reuse an existing build-attempt
directory. A fresh output attempt can use:

```sh
python3 reproduce_server_build_attempt02.py \
  --base /srv/mirbi/memory/projects/exoboot-visual-20261217-3eb8805d/connect-r02 \
  --source-subdir source-attempt02 \
  --deps /srv/mirbi/memory/projects/exoboot-companion-20261217-3eb8805d/deps \
  --gate-sha256 80b935604655c45bcbf00551ad7741709033fe692488a1c14e4239cb9a2ed2b4 \
  --attempt attempt03
```

The command is documented for reproduction; attempt03 was not run.
`source` and `source-attempt02` are separate trees, preserving earlier evidence.

## Native synthetic presentation fixture

The separately reviewed `tests/test_exoboot_visual_r02.c` and its 19 complete
inputs/dependencies were verified against `R20_NATIVE.json`, SHA-256
`90cf914bdcdce679981a6f062abbe0ef6fdd25693b9c8aa25dc60a3969efc429`.
Original dependency headers were also checked byte-for-byte against base
`46b741f4f51efd6525c22e1aa53caa2538a34815`.

The existing private host GCC compiled with `-std=c11 -O2 -Wall -Wextra
-Werror`. Compile and execution both exited zero; the test reported:

> R02 synthetic vector/cache and Zephyr presentation regressions: PASS

The log, exact command/environment and binary hash are under
`server-build/native-fixture`. This fixture has no device, SD, USB or OS
provider access. It does not qualify on-device graphics or controller timing.

## Delivery and remaining acceptance

The final EXE was downloaded as eight independently checked compressed chunks.
The combined gzip hash and decompressed byte count/hash matched the server.
The local deliverable is
`deliverables/visual-r02/windows/ExobootConnect.exe`; its receipt is
`LOCAL_DELIVERY.json`.

Server paths and hashes were handed to the desktop reviewer for the final
offline Windows run. Native providers, actual ComboBox popup/closed-field
painting, focus, high contrast, DPI, tray/flyout and controlled gateway
acceptance remain separate runtime evidence. This build lane did not launch
Windows programs, open a gateway, access physical hardware or flash firmware.
