/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../bdk/net/meapi_pcie_supply.h"
struct fixture { unsigned n,fail,change; };
static int snap(void *ctx,struct pr_snapshot *s)
{
    struct fixture *f=ctx;
    if(++f->n==f->fail)return 0;
    *s=(struct pr_snapshot){2,f->n==f->change?57:185};return 1;
}
static int read_reg(void *ctx,enum pr_supply_reg reg,uint8_t *v)
{
    struct fixture *f=ctx;
    if(++f->n==f->fail)return 0;
    *v=(uint8_t)(reg+(f->n==f->change?1:0));return 1;
}
int main(void)
{
    struct fixture f={0};
    struct pr_supply_evidence e={0};
    assert(pr_supply_capture(snap,read_reg,&f,&e)&&f.n==13&&e.flags==185);
    for(unsigned i=0;i<PR_SUPPLY_COUNT;i++)assert(e.raw[i]==i);
    for(unsigned i=1;i<=13;i++){
        f=(struct fixture){.fail=i};e.flags=99;
        assert(!pr_supply_capture(snap,read_reg,&f,&e)&&e.flags==99);
        f=(struct fixture){.change=i};
        assert(!pr_supply_capture(snap,read_reg,&f,&e)&&e.flags==99);
    }
    puts("PCIe supplies: stable capture and 26 fault cases PASS");
}
