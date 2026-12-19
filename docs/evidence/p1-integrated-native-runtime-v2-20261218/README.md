# Integrated ARM64 runtime v2: fresh qualification

This packet preserves a fresh ARM64 build from the frozen integrated source,
including the standard Linux host entropy record and optional native runtime
statistics. All 49 recorded preparation and qualification commands returned
their expected status. The tests ran under `qemu-aarch64 -cpu cortex-a57` on
the build laptop. They did not start a whole operating system or access the
physical Switch.

The addon is ready for the physical operator to stage in a new RAM directory.
It does not replace the v1 runtime used by the separate S30 experiment. It
does not establish a TLS fix, faster boot, physical network connectivity,
guest GPU acceleration or a working desktop.

## Exact inputs and output

| Item | Identity |
| --- | --- |
| Skrillex source | `a578f58150ab0d2fff54311e8d6b8ac68328def0` |
| Skrillex tree | `974931d498cceb6ca1e21275ff99f9cd7b9570e4` |
| Exoboot native owner, presenter and factory | `9d8d0e68abaf08244226405255348e5a50bc61e0` |
| Exoboot tree | `163d6334d873bf8e6cbb8df654fa789c911b608c` |
| Builder commit | `28f4f1a716e94ef896cd25dadbd940f0813571a6` |
| Builder SHA256 | `58dcf34f6fdebb44cba08c9b69313f8d7c81a94519a30507eb0e5f0b956657ce` |
| Source bundle | 58,927 bytes; SHA256 `528f77d2615196dc92d98a5ce57ec8a597330fcdfb26eb7b7ccb9801fc5ddff7` |
| Runtime addon | 1,268,188 bytes; SHA256 `58c28f3654199e72ff13830f5cf093c4bd93de5b274f4b58cf2c78aa210e572f` |
| `bin/linux_direct16` | 521,976 bytes; SHA256 `1e89f9111fbb85d3a82d1e597e6f6cab75471fdb16af7145c0b5781248ea5478` |
| Runtime manifest | SHA256 `e9127abc07c984fbe33938b92093ade3afca236bbee4630dc65c5c841006a442` |
| Runtime `SHA256SUMS` | SHA256 `373e065c489de2557fc5b9edce7c8b9b22548338f8e1e60d9d6fbce587153ce4` |
| Build history | 31,374 bytes; SHA256 `e1ee70c2d7e90f362aa338adca5765ae464cb4c33c4dd3f881d7759073976ef9` |

The source bundle has the existing `d664a40d456fafca979ea6f6ea6b8cac2b570455`
commit as its prerequisite. The build used its own clean checkout and fresh
output directory. The earlier donor checkout was checked before and after
the build and remained unchanged. The final source includes the bounded
MOVDQA store fix, previously reviewed transport/input corrections, Linux
`SETUP_RNG_SEED` adapter, statistics implementation and its corrected public
synthetic fixture. No guest kernel or package was patched.

The compiler was `/usr/bin/aarch64-linux-gnu-gcc`, GCC 15.2.0, SHA256
`50d0961827e521a7c06d7794d4b15282559a117d365a149aaca5726917ab1603`.
The builder rechecked the previously qualified EGL, VirGL, NVIDIA NvGlDemo,
GLib/libslirp/PCRE2/libatomic, libevdev and Zstd inputs by their recorded hashes.
It installed no packages. Their original provenance remains in the adjacent
[v1 packet](../p1-integrated-native-runtime-20261218/README.md) and the embedded
dependency manifests and license files. The reused private libc/loader comes
from the earlier qualified cross sysroot; it is not claimed to be a Jammy
runtime.

## Completed ARM64 controls

| Boundary | Actual observation |
| --- | --- |
| CPU | Complete native and default-profile SSE move targets passed, including the final MOVDQA store regression. |
| Standard device interfaces | Fresh MMIO endpoint, VirtIO-input and VirtIO-gpu core targets passed. |
| Input host adapter | `replay-input` passed using the actual private libevdev archive. No physical evdev device was opened. |
| Native network adapter | Actual ARM64 libslirp ARP/DHCP and closed-socket SIGPIPE controls passed. These are local protocol controls, not physical or guest Internet acceptance. |
| Native ELF loader | The existing `linux-kernel-elf` target passed. |
| Host entropy adapter | The fresh ARM64 seed target passed, including its real native `getrandom` provider and fault/transaction controls. |
| Runtime statistics | The unit compared real native fixed-cache multi-slice results with independently collected raw sums, including a terminal unsupported instruction. The integrated CLI preserved default/progress output, checked coherent counters and real cache hits, bounded clock behavior, and seed redaction. |
| Ordinary synthetic boot | The linked addon emitted exactly `cI` and halted with expected status 3. |
| Explicit budget | Explicit 8-billion-instruction/1.1-million-call limits were accepted. An implicit over-limit request was rejected. |
| Native output selection | Unbound output and invalid native output syntax were rejected. The real production factory was linked; these negative controls did not open a display. |
| Zstd and ELF composition | Both ordinary and profile16 layouts emitted `EZIBCD\0`, recorded the expected four ELF loads and exact fixture input hashes. Missing `nokaslr` and truncated Zstd input were rejected. |
| Seed record composition | Both layouts, with and without native Zstd, emitted only the public record metadata bytes `09 20` for type 9 and length 32. No seed contents or seed digest was recorded. |
| Packaged preflight | Both the ordinary and host-seed variants emitted `cI` with the expected halted status. |

Every control was built or executed from this frozen source. Previous runs
were not relabelled. Core dumps were disabled. Child trace/preload variables
were cleared before qualification. In particular, the fresh host entropy
bytes were not sent through syscall tracing, artifact hashing or log output.
The unrelated public source, executable, fixture and artifact digests remain
available for reproducibility.

The host network source retains its original POSIX feature scope. It is
compiled separately from CPU fixed-cache forced includes and then linked
into the integrated runtime, exactly as documented by the v1 qualification.
No production source bytes or diagnostics were altered for this build.

## Reproduction and integrity

Use [the pinned builder](../../../tools/p1/build_integrated_native_runtime_v2.py)
and [its recipe](../../p1-integrated-native-runtime-v2-builder.md). The exact
build arguments and dependency paths are in `runtime-manifest.json`; every
command and its raw output hashes are in `controls/commands.json`.

The build laptop path is:

```
C:\Users\mIrbI\Documents\Exoboot-Skrillex-Continuation\cab492c50379\p0\p1-integrated-runtime-20261218-v2\build-v1\integrated-runtime-arm64-addon.tar.gz
```

The long MCP request returned a transport timeout after the builder had
continued. Read-only inspection found the completed command journal and
final receipt. The build was not repeated or marked failed on the basis of
that transport outcome. `scripts/export_evidence.py` exported the completed
logs and addon into a new directory without reading guest RAM or host entropy.

After transfer, `local-integrity-review.json` records checks of all 98 raw
stdout/stderr hashes, expected statuses of all 49 commands, the source bundle,
the exact builder and all native source files against the immutable Exoboot
commit. The addon has 24 regular files and four relative SONAME symlinks.
`SHA256SUMS` covers every other regular file, including the runtime manifest.
All archive member paths, link targets, sizes and content digests were checked.

Raw streams are preserved byte for byte, including the trailing space in the
two-byte public seed metadata witness. Do not normalize raw output merely to
satisfy a whitespace checker. The compressed build history and directly
exposed controls contain the same verified bytes.

## Physical boundary

The intended new extraction root is selected by the physical operator. The
wrapper takes the existing qualified EGL and VirGL directories before runner
arguments and uses the private ordered library path
`new-runtime/lib:virgl/lib:egl/lib`. Its reused loader has SHA256
`de9354274cf75ec36e280d3a1a072c4c5736bfb77299b1dba8a10c9ea6efbd3b`.

`preflight-bzImage` and `preflight-initrd` are bounded synthetic serial/halt
fixtures, not an OS. `--rng-seed-host` and `--runtime-stats` remain explicit
options; the default does not inject a seed or collect host statistics. A
subsequent full stock guest test must record its own kernel, initrd, disk,
runtime, command line, physical observations and outcomes.

This preparation changed no physical mount, module, SD file, A-slot, S27
recovery artifact, active S30 process or host network setting.
