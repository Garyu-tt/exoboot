# Independent build integration source review

Date: 2026-12-17. Reviewer: `native_ui`. No CMake configure, compiler, linker or executable was invoked.

## Reviewed files

| File | SHA-256 |
| --- | --- |
| `CMakeLists.txt` | `f4c345fd5e70646a1f266163b2f0d31d544fdb778f5943640053a8b04bbdd42d` |
| `scripts/review_gate.py` | `97a91bb3dd3c83fe8e1b039383884642b582a254dd2afed714b42d0871bbe199` |
| `scripts/sync_shared_core.py` | `83b5c26c011af9eb988b92f20ac082a2be870513d8cf6f77f1a9c0b1a7ac89eb` |
| `third_party/exoboot_runtime/SOURCE_MANIFEST.json` | `e812e011cbabe8437cf13dfe15d9b95ee35e27cfdecd4dd26dbcbf18b3461281` |

## Source checks

The R20 content check precedes CMake's `project()` and compiler-identification probes. The C/C++ standards remain C99/C++20, and the target remains Windows x64. The new `exo_interface` library contains the canonical core/catalog/setup/theme/wire C sources; the application links this library and the Windows gateway/telemetry sources. `winhttp` is linked explicitly. The Zephyr adapter has its own static target with canonical shared and pinned runtime-header include paths; it is used by the offline Zephyr test and host-panel targets, not passed off as a second live OS inside Companion.

The gate now hashes `shared`, `tools` and `third_party/exoboot_runtime`, in addition to existing application, resource, build, script and test inputs. It includes both filenames and file-content digests in deterministic order. Its own script is part of that digest. Python cache outputs are excluded. Source changes require a new recorded substantive review before a configure can proceed. Recording the review is still an explicit operator action, not proof that runtime tests passed.

The mirror helper defaults to comparison only. `--write` is required to create or replace files. The destination must be an existing Exoboot tree with `exoboot/remote/meapi_admin.h`; the helper enumerates exactly 13 named canonical files and places them under `exoboot/interface`. It uses same-directory temporary files, flush/fsync, a fixed source-file mode and atomic replacement. It neither recursively replaces a project tree nor invokes git, a compiler, a device tool or a build. Selection of the isolated destination remains the caller's responsibility. The parent's `review/SHARED_SOURCE_IDENTITY.json` records all 13 canonical/mirror contents as identical; this reviewer did not rerun a write.

## Pinned runtime headers

Each of the four local portable headers was independently read and compared byte-for-byte to `git show 575b521debadb94074cf71643db8207a4ccdf3e0:<manifest path>` in the isolated source checkout. Its local SHA-256 also matched the manifest. This read-only comparison used the existing Git object and did not execute any header or build.

| Header | Bytes | Pinned object and manifest |
| --- | ---: | --- |
| `zephyr_runtime.h` | 1897 | Match |
| `zephyr_shell.h` | 2672 | Match |
| `zephyr_capabilities.h` | 4436 | Match |
| `iris_compose.h` | 3150 | Match |

The local flat header layout matches the adapter's include directives and the public CMake include directory. The headers' transitive includes are covered by these four files or the C standard library.

## Result

No source blocker was found in this scoped build delta. This review does not execute or replace the aggregate R20 gate, prove compiler compatibility, establish a server build result, or approve an installed firmware revision. Canonical Nyx navigation wiring remains a separate implementation/review item.
