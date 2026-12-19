# Future composed-resource capture

Owner: `/root/repo_state`; isolated branch `feat/once-composed-capture-20261218`
from Exoboot `1ac3dcafa325dfe5527f73e76db57774533c591e`.
Current native04/S33 binaries, archives and root tree remain unchanged.
No physical/USB/serial/VM operations belong to this lane.

## Implemented scope

This is a future optional evidence path on the same live native presenter used
by guest resource frames. Existing continuous `p1_native_presenter_readback`
qualification remains available, mutually exclusive with one-shot capture.
The graphics acceptance handoff still requires fresh guest and panel evidence;
historical probe images cannot stand in for either.

`EXO_NATIVE_CAPTURE_DIR` configures exclusive output and bounded buffers before
callbacks. With the variable absent, there are no capture files, signal
registration, allocations or readbacks. The callback contains only disabled
optional branches; there is no per-frame filesystem polling. An explicit
SIGUSR2 request is required. The handler only sets a `sig_atomic_t` flag, which
is consumed at a normal serialized presenter callback boundary. SIGUSR2 must
have its default disposition and be unblocked; configuration otherwise fails.
Existing source uses probe SIGALRM and scoped replay-net SIGPIPE handling, with
no existing SIGUSR2 route found. Closure restores only this capture's handler.

Only a subsequent SCANOUT/FLUSH with a real resource and texture is eligible.
Clear/cursor-only callbacks can observe the request but cannot consume it.
Composition is read from the actual back buffer, including the cursor. A capture
is published only after unchanged fence, swap and producer/consumer confirmation.
No guest changes or synthetic updates are introduced to make a frame appear.

## Arming the future integrated runtime

**Current native04/S33 does not contain this handler. Do not signal it.** First
integrate, export fresh native sources and qualify/freeze a new ARM64 runtime.
Include the capture's additional memory and files in that future admission.

Before starting that future runtime, the owning launcher may create a fresh
private directory and pass the opt-in variable to its child:

```sh
capture_dir=/run/p0/p1-next-composed-capture-01
/p0/busybox mkdir -m 700 "$capture_dir"
export EXO_NATIVE_CAPTURE_DIR="$capture_dir"
# Start the future pinned runtime through its separately reviewed launcher.
```

The directory must be owned by the runtime's effective UID, with mode 0700.
Existing final or partial names are refused; choose a new directory per attempt.
The factory opens it with `O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC`, duplicates the fd,
and reserves 0600 partial files using `O_EXCL|O_NOFOLLOW`. Invalid explicit
configuration fails factory startup rather than silently dropping the request.

After independent evidence shows that Plasma is ready, locate the actual runtime
PID in `native-presenter capture=configured trigger=SIGUSR2 pid=...`. Verify its
command line and the launcher's recorded start time/boot identity. The owner can
then request exactly one frame from that same instance:

```sh
kill -USR2 "$verified_runtime_pid"
```

Only send this after the configuration log proves that the future process has
installed the handler. This lane sends no signal and performs no target action.
The request is logged at the next callback. If the guest produces no later
resource update, it remains pending; this mechanism does not manufacture one.
Repeated signals and API requests cannot rearm a completed capture. Tests and
other serialized owners may use `p1_native_presenter_capture_request()` instead.

## Output and acceptance boundary

The successful pair is `frame.ppm` (lossless P6 RGB8, top-left origin) and
`frame.json`. Metadata records resource/texture/cursor IDs, geometry and rotation,
crop, frame counters, producer/consumer confirmation and monotonic request/confirm
times. It explicitly states `physical_panel_observed:false`,
`performance_measurement:false` and `capture_uploaded_pixels:false`.

Final names use no-overwrite links, with JSON linked last. Require final JSON
and the COMPLETE/log result. `.part` files, or a PPM without final JSON, are not
accepted captures. A competing final-name creation is refused and preserved.
File-content fsync is used; directory or power-loss durability is not claimed.

Readback, write or publication failure sets capture FAILED and logs its errno.
It does not turn an otherwise successful presentation into a GPU failure.
Conversely, a presenter fence/swap/consumer failure cannot publish accepted JSON
and retains the original presenter failure/counters. Closing a pending capture
records cancellation and preserves partial files for diagnosis.

Retain the successful pair with SHA256 hashes, raw renderer log, runtime/source
identity and guest readiness evidence. Inspect the actual image before calling
it KDE. A composed scanout image does not prove physical panel observation,
input behavior, hardware acceleration, cold boot repeatability or performance.

## Bounds and integration requirements

Dimensions must be nonzero and at most 4096 in either direction; the RGBA buffer
is capped at 16 MiB, plus one preallocated RGB scratch row. All capture allocation
and file creation occur outside callbacks. At 720 x 1280 this adds 3,688,560 bytes
of pixel/row storage and a 2,764,816-byte PPM plus bounded metadata and filesystem
overhead. This additional residency is not covered by the old S33 admission.

Readback and bounded file writes are synchronous; keep the existing outer driver
watchdog and exclude capture-enabled intervals from performance measurements.
Writes cap repeated EINTR retries. There is no new image encoder dependency or
unbounded callback log. The existing seven-file native source export still
contains all production changes, but its old archive must not be reused.

## Qualification and review

`tests/native_presenter_counters.py --capture-once --sanitizers` passed optimized
and ASan/UBSan controls. The unchanged default/continuous/counter mode also passed
optimized controls. The fixture uses Mesa llvmpipe and a real framebuffer; only
native device/EGLStream interfaces are substituted. Resource and cursor textures
come from GPU FBO clears with NULL uploads, and output is compared with an
independent framebuffer read and top-left conversion.

Controls cover the live environment/SIGUSR2 route, default-off behavior, early
frames, explicit API request, clear/cursor exclusion, rotation, one-shot behavior,
metadata, handler restoration and configuration guards. Failure controls cover
swap/consumer failures, readback error, final-name race and an actual RLIMIT_FSIZE
partial-write failure. No physical, guest, NVIDIA, leak-check or timing claim is
made by these controls. `/root/sse_baseline` reviewed frozen production read-only
and found no blocker; its durability qualification is recorded above.

Compact source-sealed results/logs are beside this handoff in `controls.json`.
Full commands, compiler output and binaries remain in:

- `/workspace/scratch/bbd0941aa1fa/presenter-capture-controls-02`
- `/workspace/scratch/bbd0941aa1fa/presenter-capture-legacy-01`

Runner arguments beyond `--capture-once --sanitizers` are the existing
`--skrillex`, `--epoxy-include`, `--egl-include`, `--virgl-include` and unique
`--output` paths recorded in those command receipts. No packages were installed.
ARM64 compilation and real guest/panel capture remain future integration gates.
