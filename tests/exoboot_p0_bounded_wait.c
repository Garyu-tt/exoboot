/* SPDX-License-Identifier: GPL-2.0-only */
#include <stdio.h>
#include "../exoboot/core/p0_bounded_wait.h"
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"line %d\n",__LINE__); return 1; } } while (0)

struct mock {
    uint32_t now, sample_cost, ready_at, reads, ticks;
    int fail, backwards, expire_before_first;
};
static uint32_t tick(void *ctx)
{
    struct mock *m = ctx;
    if (++m->ticks == 2 && m->expire_before_first) m->now += 4;
    return m->now;
}
static enum exo_p0_sample sample(void *ctx)
{
    struct mock *m = ctx;
    ++m->reads;
    if (m->backwards) --m->now;
    else m->now += m->sample_cost;
    if (m->fail) return EXO_P0_SAMPLE_UNREADABLE;
    return m->reads == m->ready_at ? EXO_P0_SAMPLE_READY : EXO_P0_SAMPLE_BUSY;
}
int main(void)
{
    struct mock m = {0};
    CHECK(exo_p0_wait_bounded(NULL,sample,&m,4,8)==EXO_P0_WAIT_INVALID && !m.ticks);
    CHECK(exo_p0_wait_bounded(tick,sample,&m,0,8)==EXO_P0_WAIT_INVALID && !m.ticks);
    CHECK(exo_p0_wait_bounded(tick,sample,&m,0x80000000u,8)==EXO_P0_WAIT_INVALID && !m.ticks);
    CHECK(exo_p0_wait_bounded(tick,sample,&m,4,0)==EXO_P0_WAIT_INVALID && !m.ticks);
    CHECK(exo_p0_wait_bounded(tick,sample,&m,4,1048577)==EXO_P0_WAIT_INVALID && !m.ticks);
    m = (struct mock){.now=UINT32_MAX-2,.sample_cost=1,.ready_at=4};
    CHECK(exo_p0_wait_bounded(tick,sample,&m,5,8)==EXO_P0_WAIT_READY && m.reads==4 && m.now==1);
    m = (struct mock){.sample_cost=1,.ready_at=4};
    CHECK(exo_p0_wait_bounded(tick,sample,&m,4,8)==EXO_P0_WAIT_DEADLINE && m.reads==4);
    m = (struct mock){.expire_before_first=1,.ready_at=1};
    CHECK(exo_p0_wait_bounded(tick,sample,&m,4,8)==EXO_P0_WAIT_DEADLINE && !m.reads);
    m = (struct mock){.fail=1};
    CHECK(exo_p0_wait_bounded(tick,sample,&m,4,8)==EXO_P0_WAIT_READ_FAULT && m.reads==1);
    m = (struct mock){.now=30,.backwards=1,.ready_at=1};
    CHECK(exo_p0_wait_bounded(tick,sample,&m,4,8)==EXO_P0_WAIT_CLOCK_FAULT && m.reads==1);
    m = (struct mock){0};
    CHECK(exo_p0_wait_bounded(tick,sample,&m,4,8)==EXO_P0_WAIT_POLL_LIMIT && m.reads==8 && m.now==0);
    puts("P0 bounded wait: wrap, expiry, read fault, rollback and stopped timer passed");
    return 0;
}
