# VirtIO GPU backing traffic per command

Adding an idle 32 KiB backing to a 64-byte active buffer raised the
logical copy volume **from 128 to 65,664 bytes per successful operation**
in this fixture. The extra 65,536 bytes are one copy in each direction
of a resource outside the only context. Splitting that resource into two
segments changed the call count but left the byte count unchanged.

The test uses Skrillex `c84b347c01184a3dbbba8d80ca5927938fd53df8`.
All 12 included repository files matched the commit. The SHA-256 of
`source/virtio_gpu.c` is
`b4ba3179ecce900a1de909cfc3fd9844d54204793c8a835857854d9311a4b3af`.
The endpoint, MMIO transport, split ring and machine are ordinary
production sources. The backend is the existing contract double from
`tests/virtio_gpu_regression.c`, driven through `tests/virtio_gpu_fixture.h`.
No VirGL renderer, physical GPU, guest application or device is involved.

## Result

The four measured successful requests were a 16-byte upload, a 16-byte
download, a one-word SUBMIT_3D with a simulated query write and a 1×1
RESOURCE_FLUSH. Each individually produced the deltas below. Resource
creation, context association and attachment all precede the baseline.

| Active bytes | Idle bytes | Idle segments | Guest → shadow | Shadow → guest | Sum in bytes | Backing memcpy calls |
|---:|---:|---:|---:|---:|---:|---:|
| 64 | 0 | 0 | 64 | 64 | 128 | 2 |
| 64 | 64 | 1 | 128 | 128 | 256 | 4 |
| 64 | 32,768 | 1 | 32,832 | 32,832 | 65,664 | 4 |
| 64 | 32,768 | 2 | 32,832 | 32,832 | 65,664 | 6 |

Each row of `result.json` contains eight per-request samples. All 32
increment the command count by exactly one. Each successful mutating
request increments `fence_waits` by one. This counts calls to finish.
The value does not measure waiting time. Additional checks per layout
cover the following cases.

* GET_DISPLAY_INFO and an invalid zero-width transfer produce zero backing
  traffic and no finish call. The transfer increments the rejection count.
* A simulated finish timeout copies all attached bytes into shadow once.
  It publishes zero bytes, increments the rejection and backend failure
  counts and leaves guest data intact. A subsequent submission fails
  before any further copying or backend call.
* The guest changes data after attachment. The test compares the uploaded
  slice, the idle shadow in descriptor order, all 65,536 bytes of the
  fixture's backing area after each request, the successful download and
  the one-byte query write. The two-segment case reverses address order.
  The existing finish callback checks that the guest still sees its old
  query byte before successful completion.

## Why the totals match

In `source/virtio_gpu.c:251–290`, `begin` validates every backing and
calls `copy_all(d, 0)`. On success `end` waits for the backend and calls
`copy_all(d, 1)`. The measured paths at lines 655–662, 703–744 and
746–759 all use this pair. With fixed attachments the successful paths
therefore account for twice the sum of attached segment lengths. These
are logical bytes passed to memcpy, counted once per copy. They exclude
command and response buffers, renderer internals, cache effects, physical
DRAM traffic and scanout. Commands changing attachment lifetime require
separate accounting. No time, throughput, speedup or G09 traffic estimate
follows from this synthetic result.

Preserving publication after a fence matters even for SUBMIT_3D. A query
can update guest-visible memory without an explicit download. Any future
selective-copy implementation needs a reliable read and write set, plus
the same failure and ordering guarantees.

## Reproduce from a Skrillex root on Linux

Set `EXOBOOT` to the absolute path of the companion checkout. Build output goes
to a fresh temporary directory. Assertions are required.

```bash
set -eu
D="$EXOBOOT/docs/evidence/p1-hoag-bridge-20261220/copy"
out=$(mktemp -d)
src=("$D/copy_traffic.c" source/virtio_gpu.c source/virtio_mmio.c
     source/virtio_block.c source/virtio_split.c source/machine.c)
build_copy_case() {
    name=$1
    shift
    nice -n 18 "$@" -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror \
        -Iinclude -Itests "${src[@]}" -o "$out/$name"
    nice -n 18 "$out/$name" > "$out/$name.json"
    cmp "$out/$name.json" "$D/result.json"
}
for cc in gcc clang; do
    build_copy_case "$cc-normal" "$cc"
    build_copy_case "$cc-trace" "$cc" -DTRACE_COPIES -fno-builtin-memcpy -Wl,--wrap=memcpy
done
build_copy_case clang-sanitize clang -fsanitize=address,undefined \
    -fno-sanitize-recover=all -fno-omit-frame-pointer
```

The optional GNU ld wrapper observes source and destination addresses
in the backing half of fixture RAM during measurement. It separately
asserts copied bytes and per-segment calls against the endpoint counters.
The regular builds run without that wrapper. GCC 15.2 and Clang 21.1.8
on Linux x86-64, both wrapped variants and the Clang sanitizer build all
produced the same JSON with SHA-256
`e4aebb2aee4ee9377c85f49b3b0da836e99f5e028d9149fcd64b8ecffba68f12`.
