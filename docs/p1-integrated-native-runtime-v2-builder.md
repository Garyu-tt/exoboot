# Prepared native runtime v2 builder

`tools/p1/build_integrated_native_runtime_v2.py` prepares a fresh ARM64
integration build using the existing private WSL cross-toolchain and pinned
native SDK. This recipe is prepared separately from the running physical
S30 addon. Its preparation is not a claim that a new complete runtime or
physical addon has been built or qualified.

The script requires an exact, clean source checkout, its commit and tree,
an immutable Git source bundle and the bundle's SHA-256. The bundle must
advertise the selected commit. The source must include the Linux host seed
adapter in `REPLAY_PLATFORM`. It is intended to receive the final root-owned
v2 integration after the separate optional CPU statistics change is ready;
no intermediate source is silently selected by the script.

Build products go to a new `--output-dir`, including a separate Make build
directory. Existing SDK inputs and the frozen d664 donor are checked and
left unchanged. The script does not install packages, update the system,
open physical devices, execute an original kernel or perform a whole-guest
boot.

## Invocation inside the existing WSL environment

```sh
python3 build_integrated_native_runtime_v2.py \
  --source /absolute/path/to/new/clean/source \
  --commit EXACT_COMMIT --tree EXACT_TREE \
  --source-bundle /absolute/path/to/source.bundle \
  --source-bundle-sha256 EXACT_BUNDLE_SHA256 \
  --output-dir /absolute/path/to/new/build-directory
```

By default this performs compilation and the small qualification controls,
then writes `qualification-receipt.json`. It does **not** package an addon.
Only an explicit `--package` invocation creates the final tarball after the
controls pass. Use another fresh output directory for a later invocation.
Source selection and packaging are therefore separate, reviewable steps.

## Reused dependencies and build details

The recipe retains the already qualified pins and paths from the v1
builder: cross GCC 15.2, NVIDIA 32.3.1 EGL/GL runtime, upstream
virglrenderer, native EGLDevice/EGLOutput owner, native presenter/factory
source at Exoboot `9d8d0e68`, libslirp with its GLib/PCRE2/libatomic
closure, libevdev and static Zstd 1.5.7. Existing manifests and exact library
hashes are checked before they are linked. The NVIDIA sample sources and
DRM/GLES headers are extracted only into the new build directory.

The original `replay_net.c` keeps its independent POSIX feature scope. It
is compiled separately from the forced CPU fixed-cache header and then
linked, using unchanged source bytes and ordinary diagnostics. The new
`tools/linux/replay_rng_seed.c` is included through the normal
`REPLAY_PLATFORM` prerequisite. It adds libc `getrandom`, without another
library or entropy implementation.

Fresh controls cover the current SIMD profiles, generic VirtIO MMIO,
input, GPU device, kernel ELF and seed installer, plus the native libslirp
ARP/DHCP and SIGPIPE tests. The final integrated executable exercises its
small native CLI, default serial fixture, explicit extended budget,
invalid output refusal, Zstd/ELF entry and host seed record in both memory
layouts. No old result is relabeled as a qualification of the new source.
The frozen statistics source supplies the native `replay-stats` unit and
real `linux_replay_stats_cli.py native` gate; both are included. The latter
runs on the actual integrated executable and checks optional counters,
default equivalence, native cache hits and compatibility with host seed
redaction.

Core dumps are disabled for the builder and its children. No syscall trace
is collected. Seed controls output only record metadata, never the seed
or a digest. The packaged preflight fixture advertises type 9 so that the
same `cI` serial witness can run with or without `--rng-seed-host`.

Packaging preserves the source bundle, native source manifest, exact
recipe, dependency/license records, per-file manifest and relative
`SHA256SUMS`. The artifact remains an additive private runtime, separate
from S27, the A-slot and the SD configuration.
