/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Use the public MMIO fixture and existing contract double, not a renderer. */
#ifdef NDEBUG
#error This test requires assertions
#endif
#define main existing_gpu_contract
#include "virtio_gpu_regression.c"
#undef main
#include <inttypes.h>

enum { ACTIVE = 64, IDLE = 0x6000, REGION = GPU_RAM_SIZE - GPU_BACKING };

#ifdef TRACE_COPIES
/* Independent GNU ld check of byte counts and per-segment memcpy calls.
 * The backing half of fixture RAM excludes both queues, commands and replies. */
static uintptr_t base;
static size_t read_bytes, written_bytes, reads, writes;
extern void *__real_memcpy(void *, const void *, size_t);
void *__wrap_memcpy(void *dst, const void *src, size_t n) {
    if (base && (uintptr_t)src - base < REGION) { read_bytes += n; ++reads; }
    if (base && (uintptr_t)dst - base < REGION) { written_bytes += n; ++writes; }
    return __real_memcpy(dst, src, n);
}
#endif

static void measure(unsigned idle, unsigned pieces) {
    Mock m = {0};
    GpuFixture *f = setup(&m);
    uint8_t *guest = f->ram + GPU_BACKING, expected[REGION], p[64];
    gpu_create_context(f, 1);
    gpu_create_resource(f, 1, 0, 64, 16, ACTIVE, 1);
    gpu_create_resource(f, 2, 0, 64, 16, 32768, 1);
    assert(gpu_resource_command(f, 0x202, 1, 1) == 0x1100); /* Only #1 in context. */
    assert(gpu_attach(f, 1, GPU_RAM + GPU_BACKING, ACTIVE) == 0x1100);
    if (pieces) {
        /* Resource #2 is never referenced by the measured requests. */
        gpu_header(p, sizeof(p), 0x106, 0);
        gpu_put(p + 24, 4, 2); gpu_put(p + 28, 4, pieces);
        for (unsigned i = 0; i < pieces; ++i) {
            unsigned off = (pieces - i - 1) * (idle / pieces);
            gpu_put(p + 32 + 16*i, 8, GPU_RAM + GPU_BACKING + IDLE + off);
            gpu_put(p + 40 + 16*i, 4, idle / pieces);
        }
        assert(gpu_send(f, p, 32 + 16*pieces, 24) == 0x1100);
    }
    /* Change both guest regions after attachment so stale copies are observable. */
    for (unsigned i = 0; i < REGION; ++i)
        expected[i] = guest[i] = (uint8_t)(0x19 + 7*i + (i >> 8));
    const unsigned total = ACTIVE + idle;
    SkrVirtioGpuStats prev = f->gpu.stats;
    unsigned finished = m.finishes;
    printf("%s    {\"idle_bytes\":%u,\"idle_segments\":%u,\"deltas\":{", idle ? ",\n" : "", idle, pieces);
#ifdef TRACE_COPIES
    base = (uintptr_t)guest;
#endif
    const char *names[] = {"display_info", "bad_width", "upload16", "download16",
                           "submit4", "flush1x1", "finish_timeout", "failed_retry"};
    for (unsigned i = 0; i < sizeof(names) / sizeof(*names); ++i) {
        if (i == 0) {
            gpu_header(p, 24, 0x100, 0);
            assert(gpu_send(f, p, 24, 408) == 0x1101);
        } else if (i == 1) {
            assert(gpu_transfer(f, 0x205, 1, 1, 0, 1, 8) == 0x1205);
        } else if (i == 2) {
            assert(gpu_transfer(f, 0x205, 1, 1, 16, 1, 8) == 0x1100);
            assert(!memcmp(m.uploaded, expected + 8, 16));
            for (unsigned k = 0; k < pieces; ++k) {
                unsigned length = idle / pieces;
                assert(!memcmp(m.shadow[2] + k*length,
                               expected + IDLE + (pieces - k - 1)*length, length));
            }
        } else if (i == 3) {
            assert(gpu_transfer(f, 0x206, 1, 1, 16, 1, 16) == 0x1100);
            memset(expected + 16, 0x7c, 16);
        } else if (i == 5) {
            gpu_header(p, 48, 0x104, 0);
            gpu_put(p + 32, 4, 1); gpu_put(p + 36, 4, 1); gpu_put(p + 40, 4, 1);
            assert(gpu_send(f, p, 48, 24) == 0x1100);
        } else {
            gpu_header(p, 36, 0x207, 1); gpu_put(p + 24, 4, 4); gpu_put(p + 32, 4, 0x04030201);
            if (i == 6) expected[0] = guest[0] = 0x19;
            m.mutate_query = m.check_private = 1; m.timeout = i >= 6;
            assert(gpu_send(f, p, 36, 24) == (i == 4 ? 0x1100u : 0x1200u));
            m.check_private = 0;
            if (i == 4) expected[0] = 0x52;
            else assert(f->gpu.failed && f->gpu.last_backend_error == SKR_VIRTIO_GPU_TIMEOUT);
            assert(m.submits == (i == 4 ? 1u : 2u));
        }
        assert(!memcmp(guest, expected, REGION));
        SkrVirtioGpuStats now = f->gpu.stats;
        uint64_t from = now.copied_from_guest - prev.copied_from_guest;
        uint64_t to = now.copied_to_guest - prev.copied_to_guest;
        uint64_t waits = now.fence_waits - prev.fence_waits;
        uint64_t rejected = now.rejected - prev.rejected;
        uint64_t failures = now.backend_failures - prev.backend_failures;
        assert(now.commands == prev.commands + 1);
        assert(from == (i >= 2 && i <= 6 ? total : 0));
        assert(to == (i >= 2 && i <= 5 ? total : 0));
        assert(waits == (from != 0) && m.finishes == finished + waits);
        assert(rejected == (i == 1 || i >= 6) && failures == (i == 6));
#ifdef TRACE_COPIES
        assert(read_bytes == from && written_bytes == to);
        assert(reads == (from ? pieces + 1 : 0) && writes == (to ? pieces + 1 : 0));
        read_bytes = written_bytes = reads = writes = 0;
#endif
        printf("%s\"%s\":[%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64 "]",
               i ? "," : "", names[i], from, to, waits, rejected, failures);
        prev = now; finished = m.finishes;
    }
#ifdef TRACE_COPIES
    base = 0;
#endif
    printf("}}");
    teardown(f);
}

int main(void) {
    puts("{\n  \"scope\":\"synthetic-virtio-gpu-backing\",\n  \"active_bytes\":64,"
         "\n  \"columns\":[\"copied_from_guest_bytes\",\"copied_to_guest_bytes\","
         "\"fence_waits\",\"rejected\",\"backend_failures\"],\n  \"cases\":[");
    measure(0, 0); measure(64, 1); measure(32768, 1); measure(32768, 2);
    puts("\n  ]\n}");
    return 0;
}
