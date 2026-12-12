/* SPDX-License-Identifier: GPL-2.0-only */
#include <stdio.h>
#include <string.h>
#include "../exoboot/core/p0_reservation_layout.h"

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "check failed: line %d\n", __LINE__); return 1; } } while (0)

static struct exo_p0_reservation_layout sentinel(void)
{
    return (struct exo_p0_reservation_layout){{1,2}, {3,4}, {5,6}, {7,8}};
}

static int unchanged(struct exo_p0_reservation_layout a, struct exo_p0_reservation_layout b)
{
    return a.executable.base == b.executable.base && a.executable.length == b.executable.length &&
           a.workspace.base == b.workspace.base && a.workspace.length == b.workspace.length &&
           a.guard.base == b.guard.base && a.guard.length == b.guard.length &&
           a.stack.base == b.stack.base && a.stack.length == b.stack.length;
}


static int call_storage_cases(void)
{
    const struct exo_p0_rw_request w = {4656, 16}, r = {24, 8}, c = {33, 64};
    const struct exo_p0_call_storage old = {{1,2},{3,4},{5,6}};
    struct exo_p0_call_storage p = old;
    const struct exo_p0_span exact = {0x4001, 4768};
    CHECK(exo_p0_plan_call_storage(exact,w,r,c,&p));
    CHECK(p.workspace.base == 0x4010 && p.workspace.length == 4656);
    CHECK(p.receipt.base == 0x5240 && p.receipt.length == 24);
    CHECK(p.context.base == 0x5280 && p.context.length == 33);
    p = old;
    CHECK(!exo_p0_plan_call_storage((struct exo_p0_span){exact.base,exact.length-1},w,r,c,&p));
    CHECK(p.workspace.base == 1 && p.workspace.length == 2 && p.receipt.base == 3 &&
          p.receipt.length == 4 && p.context.base == 5 && p.context.length == 6);
    CHECK(!exo_p0_plan_call_storage(exact,w,r,c,NULL));
    CHECK(!exo_p0_plan_call_storage(exact,(struct exo_p0_rw_request){0,8},r,c,&p));
    CHECK(!exo_p0_plan_call_storage(exact,w,(struct exo_p0_rw_request){24,0},c,&p));
    CHECK(!exo_p0_plan_call_storage(exact,w,r,(struct exo_p0_rw_request){33,3},&p));
    CHECK(!exo_p0_plan_call_storage((struct exo_p0_span){UINT64_MAX-10,11},w,r,c,&p));
    const struct exo_p0_rw_request one = {1, 1};
    CHECK(exo_p0_plan_call_storage((struct exo_p0_span){UINT64_MAX-3,3},one,one,one,&p));
    CHECK(p.context.base == UINT64_MAX - 1);
    p = old;
    CHECK(!exo_p0_plan_call_storage((struct exo_p0_span){UINT64_MAX-3,3},one,one,
          (struct exo_p0_rw_request){1,8},&p));
    CHECK(p.context.base == 5 && p.context.length == 6);
    puts("P0 call storage: aligned disjoint spans, short capacity and overflow checked");
    return 0;
}

int main(void)
{
    CHECK(call_storage_cases() == 0);
    unsigned cases = 0;
    for (uint64_t g = 1; g <= 16; g *= 2)
        for (uint64_t c = 1; c <= 2*g; ++c)
            for (uint64_t w = 1; w <= 2*g; ++w)
                for (uint64_t s = 1; s <= 2*g; ++s) {
                    /* Independent oracle, all values here are small. */
                    uint64_t cp = 1 + (c - 1) / g;
                    uint64_t wp = 1 + (w - 1) / g;
                    uint64_t sp = 1 + (s - 1) / g;
                    uint64_t need = (cp + wp + 1 + sp) * g;
                    struct exo_p0_span owned = {13*g, need};
                    struct exo_p0_requirements required = {c,w,s};
                    struct exo_p0_reservation_layout p = sentinel();
                    CHECK(exo_p0_plan_reservation(owned, g, required, &p));
                    CHECK(p.executable.base == owned.base && p.executable.length == cp*g);
                    CHECK(p.workspace.base == p.executable.base + p.executable.length && p.workspace.length == wp*g);
                    CHECK(p.guard.base == p.workspace.base + p.workspace.length && p.guard.length == g);
                    CHECK(p.stack.base == p.guard.base + g && p.stack.length == sp*g);
                    CHECK(p.stack.base + p.stack.length == owned.base + owned.length);
                    owned.length -= g;
                    p = sentinel();
                    CHECK(!exo_p0_plan_reservation(owned, g, required, &p) && unchanged(p,sentinel()));
                    cases += 2;
                }

    const struct exo_p0_span valid = {4096, 4096*9};
    const struct exo_p0_requirements required = {1024, 4656, 8192}; /* Synthetic requirements only. */
    struct exo_p0_reservation_layout p = sentinel();
    CHECK(!exo_p0_plan_reservation(valid, 4096, required, NULL));
    CHECK(!exo_p0_plan_reservation(valid, 0, required, &p) && unchanged(p,sentinel()));
    CHECK(!exo_p0_plan_reservation(valid, 3, required, &p) && unchanged(p,sentinel()));
    CHECK(!exo_p0_plan_reservation((struct exo_p0_span){4097,4096*9},4096,required,&p) && unchanged(p,sentinel()));
    CHECK(!exo_p0_plan_reservation((struct exo_p0_span){4096,4096*9-1},4096,required,&p) && unchanged(p,sentinel()));
    CHECK(!exo_p0_plan_reservation((struct exo_p0_span){UINT64_MAX-4095,4096},4096,required,&p) && unchanged(p,sentinel()));
    CHECK(!exo_p0_plan_reservation(valid, 4096, (struct exo_p0_requirements){0,1,1}, &p) && unchanged(p,sentinel()));
    CHECK(!exo_p0_plan_reservation(valid, 4096, (struct exo_p0_requirements){1,0,1}, &p) && unchanged(p,sentinel()));
    CHECK(!exo_p0_plan_reservation(valid, 4096, (struct exo_p0_requirements){1,1,0}, &p) && unchanged(p,sentinel()));
    CHECK(!exo_p0_plan_reservation(valid, 4096, (struct exo_p0_requirements){UINT64_MAX,1,1}, &p) && unchanged(p,sentinel()));
    CHECK(exo_p0_plan_reservation((struct exo_p0_span){UINT64_MAX-4,4}, 1,
                                 (struct exo_p0_requirements){1,1,1}, &p));
    CHECK(p.stack.base == UINT64_MAX - 1 && p.stack.length == 1);
    CHECK(exo_p0_plan_reservation(valid,4096,required,&p));
    CHECK(p.workspace.length == 8192);
    printf("P0 reservation geometry: %u placement/refusal cases and 12 edge cases passed\n",cases);
}
