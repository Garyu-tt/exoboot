# Integrated ARM64 runtime for the stock GPU driver gate

This packet prepares the exact runtime for the next physical S30 experiment.
It contains completed ARM64 software controls under `qemu-aarch64 -cpu cortex-a57`.
It does **not** report a physical execution, a completed stock guest boot, guest
GPU acceleration, a working desktop, an optical observation, or performance.
The physical operator records those results separately.

## Frozen inputs and output

| Item | Exact identity |
| --- | --- |
| Skrillex commit | `d664a40d456fafca979ea6f6ea6b8cac2b570455` |
| Skrillex tree | `bd9747e03e92d9575ef713c29204a0d85b8939ad` |
| Exoboot native owner, presenter and factory | `9d8d0e68abaf08244226405255348e5a50bc61e0` |
| Exoboot tree | `163d6334d873bf8e6cbb8df654fa789c911b608c` |
| Addon | 1,371,264 bytes; SHA256 `e3c75100fa16565a70d678c7ce549079e7f11719939f09d27015941861d50e00` |
| `bin/linux_direct16` | 521,496 bytes; SHA256 `73cde071b1df44047c75026a5f0f21c2a214a6b7aca2f181cb653e6886845df8` |
| Runtime manifest | SHA256 `df7530d52f1114a7c1c45618f30082bf29db49df85ec342f981de00688fa99df` |
| Runtime `SHA256SUMS` | SHA256 `5f836e91d8079068319d9d82b3d920e82720e5f1d2ea80496f609ac48d9b6c86` |
| Build history | 58,572 bytes; SHA256 `139ad02858cdb78880ab2380be367e56c40935b9147d68eb8e8394a811a94f91` |

The runtime combines the standard VirtIO-net/libslirp, VirtIO-gpu/upstream
VirGL, optional native output factory, VirtIO-input/libevdev and native
Zstd/ELF loader paths. The new MOVDQA CPU work is deliberately outside this
freeze. The guest kernel, its modules and diagnostic initramfs were not changed
by this build.

The native display owner uses the previously qualified original NVIDIA
32.3.1 NvGlDemo EGLDevice/EGLStream implementation. The portable renderer
adapter uses upstream virglrenderer 1.3.0. This addon depends on the already
preserved EGL and VirGL runtime directories; it does not install system
libraries or replace a native driver.

## Checks performed

| Boundary | Observed result |
| --- | --- |
| ARM64 SIMD targets | Both `x64-system-sse-move` targets passed, including the fe7 MOVAPS/PSRLQ/PSLLQ/ORPS regression matrix. |
| ARM64 input runner | `replay-input` passed with the actual private libevdev build. No physical input device was opened. |
| ELF loader | `linux-kernel-elf` passed. |
| Native network adapter | Actual ARM64 libslirp ARP/DHCP and closed-socket SIGPIPE controls passed. This is not physical network access. |
| Dynamic dependency closure | The qualified private ARM64 loader resolved all DT_NEEDED entries. The addon supplies libslirp, GLib, PCRE2 and libatomic; EGL/VirGL/libc remain in their qualified private directories. |
| Ordinary native mode | The synthetic kernel emitted exactly `cI` and halted with expected status 3. |
| Extended limit | Explicit 8-billion/1.1-million limits accepted; the same implicit larger budget was rejected. |
| Output selection | Unbound output selection and invalid native output syntax were rejected. The actual production factory was linked; this negative did not open a display. |
| Native Zstd/ELF mode | Exact `EZIBCD\0` serial witness, expected four ELF loads and all source/payload/ELF hashes, with both ordinary and profile16 RAM layouts. |
| Negative loader inputs | An explicit command line without `nokaslr`, and a truncated Zstd frame, were rejected before guest execution. |
| Unchanged original Ubuntu kernel | A single 1,000-instruction native entry slice at 1,536 MiB/profile16 stopped at the requested budget, RIP `0x100084f`, calls 1. No second cold boot was started. |

The original kernel remains 15,128,968 bytes with SHA256
`fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be`.
Its extracted ELF is 66,692,624 bytes with SHA256
`f883f62f6ac4bc06f4e295f74f16fccf10eece84c249aee772b4297a70ddf390`.
The actual bounded-entry log records `guest instruction budget exhausted`,
1,000 retired instructions and no unsupported opcode stop.

Raw command arrays and stdout/stderr are preserved in `build-history.tar.gz`.
The `controls/` directory exposes the decisive records directly. The complete
history also retains previous failures; a failing build was never relabelled
as a passing run.

## Three corrected preparation issues

1. The first private dependency closure omitted `libatomic.so.1`, a real GLib
   dependency. The original matching Debian ARM64 package was extracted into
   a separate private directory. Both real network controls then passed.
2. The fixed CPU cache forced include loads glibc feature macros before
   `replay_net.c` defines its own POSIX scope. With this compiler/sysroot the
   original net source produced a strict macro-redefinition error. The final
   build compiles the **unchanged** net source as a separate host object with
   its ordinary POSIX scope, as in its passing unit controls. No diagnostic was
   disabled, and no source or guest package was patched. CPU cache macros do
   not alter the ReplayNet or machine ABI.
3. A negative fixture omitted `--cmdline`, but the existing default command
   line already includes `nokaslr`. The resulting successful synthetic run was
   correct. The fixture was corrected to supply an explicit command line
   without that token. The frozen binary was reused and the corrected negative
   rejected the input before any native synchronization. Both records remain.

`build-v4` completes packaging and the remaining controls using the exact
binary linked in `build-v3`. It does not rebuild a different production binary.
`scripts/build_integrated_runtime_final.py` contains the corrected complete
recipe for a fresh reproduction; `finish_integrated_runtime_v4.py` records the
actual continuation. Compilation commands, compiler hashes and original raw
results remain available for comparison.

## Private dependency provenance

The compiler is `/usr/bin/aarch64-linux-gnu-gcc`, Ubuntu 15.2.0, SHA256
`50d0961827e521a7c06d7794d4b15282559a117d365a149aaca5726917ab1603`.
No system package installation was performed.

| Component | Original source and result |
| --- | --- |
| libslirp | Debian `4.8.0-1+deb13u1` ARM64 runtime and headers, extracted unchanged; runtime SHA256 `ffe556f1ce4bf3470de7650fa0028dca636cad14ef8643696c62a4fdfe08d0e0`. |
| GLib | Debian `2.84.4-3~deb13u5` ARM64; runtime SHA256 `a8458849feaa22469c20baf36917c3538bf75d52da710097b5829b6d4a95a6d1`. |
| PCRE2 | Debian `10.46-1~deb13u3` ARM64; runtime SHA256 `4b3eb9a1c37310c689a156a7c0431ec0148a375b9bbe40725a4af7378a6bc1d5`. |
| libatomic | Debian GCC `14.2.0-19` ARM64; runtime SHA256 `6465c95aef505776652e9caf582d54c67b8e6314ae5a26973bd188b8f5d56c8e`. Matching gcc-14-base copyright was recovered separately. |
| libevdev | Original upstream `1.13.7` archive SHA256 `0caf824971108f15bb2ad356433bae198d7d3bf1e82d43f63626e069e060bfa6`; private static archive SHA256 `676d43e4e8d4be842ded30894110d1ea18d2f04306d2a6118dab73cffb0b5b14`. |
| Zstd | Original upstream `1.5.7` archive SHA256 `eb33e51f49a15e023950cd7825ca74a4a2b43db8354825ac24fc1b7ee09e6fa3`; private decompression-only static archive SHA256 `64ee462b5101d7aa1f74b4061316c8771989f4a9d5ce0181942ad762ef9bef6f`. |

Package URLs and exact original package digests are in `dependencies/receipt.json`
and `atomic/receipt.json`. The Debian packages were checked against SHA256 values
from the primary Debian package pages and retrieved over HTTPS; this packet
does not claim an additional GPG verification of those packages. Their copyright
files are included in the addon. The upstream [libevdev source archive](https://www.freedesktop.org/software/libevdev/libevdev-1.13.7.tar.xz)
and [Zstd release](https://github.com/meta/zstd/releases/tag/v1.5.7) remain
unmodified. `tools/p1/build_host_zstd_arm64.py` supplies the separate pinned
decoder build and actual ARM64 API control.

## Reproduction and staging boundary

The evidence scripts retain the exact task directory layout used on the build
laptop. `B` identifies that workspace root. Restore the pinned EGL, VirGL,
NvGlDemo and dependency inputs named by the manifests, import the Skrillex
bundle on its recorded `790ff4938571f2befafb3424059a5637decc2fb0`
prerequisite, and verify the resulting `d664a40` tree before running the complete
build recipe in a new output directory. The addon includes both the source
bundle and the native source snapshot. `local-integrity-review.json` records
that the latter matches the immutable Exoboot commit byte for byte.

The runtime archive contains 30 regular files and four relative SONAME symlinks.
`SHA256SUMS` lists every other regular file, including `MANIFEST.json`; the
manifest also lists the symlink targets and their resolved bytes. Archive paths
and all hashes were checked again after transfer back to the workspace.

The intended physical staging root is a fresh RAM directory:

```
/run/p0/p1-a6a743/native-runtime-v1/
  bin/linux_direct16
  lib/
  run-linux-direct16.sh
  preflight-bzImage
  preflight-initrd
  MANIFEST.json
  SHA256SUMS
```

The launch wrapper takes the already qualified EGL and VirGL directories before
the runner arguments. It invokes the existing private loader with
`--inhibit-cache` and the ordered library path
`new-runtime/lib:virgl/lib:egl/lib`, and selects the existing NVIDIA EGL JSON.
The loader itself is unchanged, SHA256
`de9354274cf75ec36e280d3a1a072c4c5736bfb77299b1dba8a10c9ea6efbd3b`.
Its graphics execution is reserved for the physical operator. The preflight
fixture is a synthetic serial/halt control, not an OS acceptance result.

S27, A-slot, SD contents, physical device nodes and network settings were not
modified by this preparation lane. Full physical-driver, guest scanout, guest
network and desktop acceptance remain separate experiments.
