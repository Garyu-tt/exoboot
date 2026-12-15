/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "capability.h"
struct fixture { unsigned calls; int fail, duplicate, zero; };
static int read_point(void *ctx, size_t i, struct as_cap_point *p)
{
    struct fixture *f = ctx;
    ++f->calls;
    if ((int)i == f->fail) return 0;
    p->rate_khz = f->zero && i == 1 ? 0 : 1000u + (uint32_t)(f->duplicate ? 0 : i);
    p->trained = (uint32_t)(i % 2);
    return 1;
}
int main(void)
{
    unsigned checks = 0;
#define CHECK(x) do { assert(x); ++checks; } while (0)
    for (int soc = 0; soc <= 3; ++soc)
        for (int phase = 0; phase <= 3; ++phase)
            for (int ready = 0; ready <= 1; ++ready)
                for (int count = -1; count <= 12; ++count) {
                    struct fixture f = {0,-1,0,0};
                    struct as_cap_memory r = as_cap_memory_snapshot(soc,phase,ready,count,read_point,&f);
                    int active = soc == AS_CAP_ERISTA && phase == AS_CAP_PREBOOT && ready;
                    int good = active && count > 0 && count <= 11;
                    CHECK(r.state == (good ? AS_CAP_READ_ONLY : active && (count < 0 || count > 11) ? AS_CAP_INVALID : AS_CAP_UNAVAILABLE));
                    CHECK(r.count == (good ? (size_t)count : 0));
                    CHECK(f.calls == (good ? (unsigned)count : 0));
                    if (good) for (int i = 0; i < count; ++i) {
                        CHECK(r.points[i].rate_khz == 1000u + (unsigned)i);
                        CHECK(r.points[i].trained == (unsigned)(i % 2));
                    }
                }
    struct fixture f = {0,1,0,0};
    struct as_cap_memory r = as_cap_memory_snapshot(AS_CAP_ERISTA,AS_CAP_PREBOOT,1,3,read_point,&f);
    CHECK(r.state == AS_CAP_INVALID && !r.count && !r.points[0].rate_khz && f.calls == 2);
    f = (struct fixture){0,-1,1,0};
    r = as_cap_memory_snapshot(AS_CAP_ERISTA,AS_CAP_PREBOOT,1,3,read_point,&f);
    CHECK(r.state == AS_CAP_INVALID && !r.count && !r.points[0].rate_khz);
    f = (struct fixture){0,-1,0,1};
    r = as_cap_memory_snapshot(AS_CAP_ERISTA,AS_CAP_PREBOOT,1,3,read_point,&f);
    CHECK(r.state == AS_CAP_INVALID && !r.count && !r.points[0].rate_khz);
    r = as_cap_memory_snapshot(AS_CAP_ERISTA,AS_CAP_PREBOOT,1,3,NULL,NULL);
    CHECK(r.state == AS_CAP_INVALID && !r.count);
    printf("ASMODEUS R05: %u checks PASS\n", checks);
    return 0;
}
