# R03 native desktop build receipts

Two clean Windows x64 cross-builds of each application completed on `mirbi-linux` on 2026-12-17. The two outputs of each target are byte-identical. The reviewed production delta consists of Connect's native list-height cap and tray-menu anchor, and Companion's focused Inspector control reveal after resize/DPI layout.

| Application | Bytes | SHA-256 |
| --- | ---: | --- |
| ExobootConnect.exe | 1,470,976 | `62380bf3ebe7fb4f4741b85cd971d5c9ea2f17a16622b4f9b8ada2acf1f1f502` |
| ExobootCompanion.exe | 1,815,552 | `a5970906c32d54bea02f9023ad9d1034d3aa738e9228ad79d50afa2960740f8e` |

No compiler correction was needed. All auxiliary/test targets also matched within their pairs; their hashes are unchanged from R02. Building those executables is not a claim that they were executed again. Windows runtime, physical-device, firmware-theme and rollback acceptance are outside these build receipts.

## Reproduce from the published repository

Use Python 3 on the existing `mirbi-linux` server, with the already extracted SDK directories and their pinned distribution archives. There are no installation or download steps. No source-repository build directory or existing output is overwritten.

```sh
python3 design/exoboot-ui-r03/review/build/reproduce.py \
  --deps /path/to/existing-deps \
  --output /path/to/new-r03-reproduction
```

The repository root is inferred from the script's location. To run a copy of the script elsewhere, supply `--repo /path/to/repository`. `--project connect` or `--project companion` selects one application; the default is both. `--output` must not exist and must be outside the repository and SDK roots. The existing Connect recipe retains its `mirbi-linux` identity check; this wrapper does not bypass it.

Before any compiler command, the wrapper verifies the exact active R03 gates, source freezes, reviewed files and review receipts. It checks the SDK archive hashes against [DEPENDENCIES.lock.json](../../../../tools/exoboot/companion/DEPENDENCIES.lock.json). Each application is copied into two separate fresh source directories. Connect uses the unchanged prior CMake/Release recipe, and Companion uses the unchanged `build_server.sh` MinSizeRel recipe, source-prefix mapping, stripping and PE inspection. Each build permits at most two compiler jobs. The script compares every EXE in the clean pair and requires the main application's exact hash above. It never starts a Windows executable or opens a USB device.

Required SDK archives/directories:

| Dependency | Version | Distribution SHA-256 |
| --- | --- | --- |
| LLVM-MinGW UCRT x86_64 | 20261117 | `e7a15a49a2ea95e9f3d8a9d0cfabe5052a4b10fb4777cc54de5a8c27b64bb701` |
| CMake Linux x86_64 | 3.31.12 | `0dc2e9a6860f06bf10bd8fadc03e35d9eeb4df46e33763a7e480e987758f385c` |
| Ninja Linux | 1.13.2 | `5749cbc4e668273514150a80e387a957f933c6ed3f5f11e03fb30955e2bbead6` |
| Microsoft WebView2 SDK | 1.0.3179.45 | `70bd381c5d67f97a6a80294001cde125ab5b24b6d36098ad901d8e15efd752d0` |

The actual original commands, source/build directories, environment flags, tool versions and dependency pins are preserved in the receipts. The primary wrapper is portable with respect to checkout, SDK and output paths; the `recorded-*` scripts are exact historical evidence of the original run and may contain its server lane guard. The new portable wrapper itself has been source-reviewed and syntax-parsed; the four recorded actual builds used the historical wrappers and unchanged recipes. No additional build is asserted merely because this convenience wrapper is supplied.

## Evidence layout

- [BUILD_RESULTS.json](BUILD_RESULTS.json) records both successful clean pairs and all artifact hashes.
- [SOURCE_ONLY_VALIDATION.json](SOURCE_ONLY_VALIDATION.json) records the portable helper's syntax and read-only checks on both the repository inputs and fresh minimal source copies. It records no additional build or Windows execution.
- [connect/reproducibility.json](connect/reproducibility.json) and [companion/reproducibility.json](companion/reproducibility.json) bind the two attempt receipts for each product.
- Each product's `r03-logs/attemptNN-result.json` binds the complete captured recipe log. Connect's nested `logs/` additionally records the original configure/build commands and tool-version output. Companion's `source-attemptNN/.../dist/pe-inspection.txt` records each stripped main EXE's PE metadata/imports.
- Each `input-manifest.json` preserves the exact original staging-file hashes. Paths beginning with `source/` refer to repository-relative files after that prefix at build time; the remaining entries refer to the recorded wrapper, dependency lock and patch used in the isolated lane. `recorded-server-wrapper.py` preserves the manifest's original `run_native_build.py` bytes; Connect's `recorded-connect-recipe.py` preserves its `reproduce_server_build_r02.py`. These historical manifests are not silently rewritten for publication. The full Companion snapshot names the already public R02 QA documents/images by hash, but does not copy any Windows QA receipt or screenshot into this build-proof folder.
- Each `R20-R03.json` and `source-freeze-r03.json` is byte-identical to the active source review gate/freeze used in those builds. The repository's active gates are under each application's `review/`; historical R02 gates remain under explicitly named `R20_CONNECT_R02.json` and `R20_R02.json`.
- [PUBLIC_BUILD_EVIDENCE.json](PUBLIC_BUILD_EVIDENCE.json) lists this public evidence pack's files, sizes and SHA-256 values. It excludes itself to avoid a self-referential digest.

The original source tree was the published `f02bb8a61d99320a084a8dba1ee5c11a489d2be9`, with exactly the two reviewed native source files changed. The root source approval SHA-256 is `3e74af93f962b3cb2e19a8732250b0dd3963c1b64de9bd90b13cf58d76fd2dae`; independent desktop source review is `3ac947272fbcfbef66dca0d7dec614ade6606ff22694f57cc7f1aad1214752b7`. No product source, active gate or SDK was changed during the four builds.

This folder intentionally contains no EXEs, SDKs, transfer chunks, full-source archives, Windows profiles, private screenshots, or application backups. Synthetic package ZIP fixtures remain in the Companion test sources and are included in the source freeze; they are not transfer archives.
