/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "startup_memory.h"
struct fixture { unsigned calls; struct as_cap_memory table; };
static struct as_cap_memory read_table(void *ctx)
{
    struct fixture *f = ctx;
    ++f->calls;
    return f->table;
}
int main(void)
{
    unsigned checks = 0;
#define CHECK(x) do { assert(x); ++checks; } while (0)
    struct as_startup_memory initial = {0};
    CHECK(initial.state == AS_STARTUP_NOT_CAPTURED);
    for (int soc=0; soc<=3; ++soc)
        for (int status=-1; status<=1; ++status)
            for (unsigned mode=0; mode<7; ++mode) {
                struct fixture f = {0};
                f.table.state = mode == 0 ? AS_CAP_UNAVAILABLE : mode == 1 ? AS_CAP_INVALID : AS_CAP_READ_ONLY;
                f.table.count = mode <= 2 ? 0 : mode == 3 ? 12 : 2;
                f.table.points[0] = (struct as_cap_point){800000,1};
                f.table.points[1] = (struct as_cap_point){mode==4 ? 0u : mode==5 ? 800000u : 1600000u,0};
                struct as_startup_memory v = as_startup_capture(soc,status,read_table,&f);
                int active = !status && soc == AS_CAP_ERISTA;
                enum as_startup_state expect = status ? AS_STARTUP_INIT_FAILED : !active ? AS_STARTUP_UNSUPPORTED :
                    mode==0 ? AS_STARTUP_EMPTY : mode==6 ? AS_STARTUP_OBSERVED : AS_STARTUP_INVALID;
                CHECK(v.state == expect);
                CHECK(v.soc == (enum as_cap_soc)soc);
                CHECK(f.calls == (unsigned)active);
                CHECK(v.table.count == (expect==AS_STARTUP_OBSERVED ? 2u : 0u));
                CHECK(v.table.state == (expect==AS_STARTUP_OBSERVED ? AS_CAP_READ_ONLY : AS_CAP_UNAVAILABLE));
                if (expect==AS_STARTUP_OBSERVED) {
                    f.table.points[0].rate_khz=0;
                    CHECK(v.table.points[0].rate_khz==800000 && v.table.points[0].trained==1);
                    CHECK(v.table.points[1].rate_khz==1600000 && v.table.points[1].trained==0);
                    CHECK(v.table.points[2].rate_khz==0);
                } else CHECK(v.table.points[0].rate_khz==0);
            }
    CHECK(as_startup_capture(AS_CAP_ERISTA,0,NULL,NULL).state==AS_STARTUP_INVALID);
    printf("R10 startup memory: %u checks PASS\n",checks);
    return 0;
}
