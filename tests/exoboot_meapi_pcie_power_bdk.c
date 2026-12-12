/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../bdk/net/meapi_pcie_power_bdk.h"
struct fixture {
    struct pr_snapshot s;
    uint32_t reg[PR_POWER_REG_COUNT];
    unsigned reads,snaps,fail_read,fail_snap,change_read,change_snap;
};
static int snapshot(void *ctx,struct pr_snapshot *out)
{
    struct fixture *f=ctx;
    if(++f->snaps==f->fail_snap)return 0;
    *out=f->s;
    if(f->snaps==f->change_snap)out->flags^=PR_UPHY_RESET;
    return 1;
}
static int read_reg(void *ctx,enum pr_power_reg r,uint32_t *out)
{
    struct fixture *f=ctx;
    assert((unsigned)r==f->reads%PR_POWER_REG_COUNT);
    if(++f->reads==f->fail_read)return 0;
    *out=f->reg[r];
    if(f->reads==f->change_read)*out^=1;
    return 1;
}
int main(void)
{
    const unsigned flags[]={56,57,61,63,61,57};
    const enum pr_power_primitive kinds[]={PR_PRIMITIVE_GATE,PR_PRIMITIVE_CLOCK_SET,
        PR_PRIMITIVE_CLOCK_SET,PR_PRIMITIVE_CLOCK_CLEAR,PR_PRIMITIVE_CLOCK_CLEAR,PR_PRIMITIVE_GATE};
    const uint32_t values[]={1,256,64,64,256,0};
    unsigned cases=0,accepted=0,evidence=0,failures=0;
    for(unsigned chip=0;chip<16;chip++)
    for(unsigned f=0;f<256;f++)
    for(unsigned action=0;action<8;action++){
        struct pr_snapshot s={chip,f};
        struct pr_power_command c={PR_PRIMITIVE_GATE,99};
        int ok=(chip==1||chip==2)&&action<6&&f==flags[action];
        assert(pr_power_plan(&s,(enum pr_power_action)action,&c)==ok);
        if(ok){assert(c.primitive==kinds[action]&&c.value==values[action]);accepted++;}
        else assert(c.primitive==PR_PRIMITIVE_GATE&&c.value==99);
        cases++;
    }
    for(unsigned chip=1;chip<=2;chip++)
    for(unsigned f=0;f<256;f++)
    for(unsigned bits=0;bits<16;bits++){
        struct fixture x={.s={chip,f},.reg={(bits&1u)?8u:0,
            (bits&2u)?1u<<31:0,(bits&4u)?1u<<11:0,(bits&8u)?1u<<24:0}};
        struct pr_power_evidence e={0};
        assert(pr_power_capture_evidence(snapshot,read_reg,&x,&e));
        assert(x.snaps==3&&x.reads==8&&e.chip==chip&&e.flags==f&&e.decoded==(chip==1));
        assert(e.clamp_raw==x.reg[0]&&e.plle_base==x.reg[1]&&
            e.plle_misc==x.reg[2]&&e.plle_aux==x.reg[3]);
        assert(e.clamp_bit==(chip==1&&!!(bits&1)));
        assert(e.plle_enabled==(chip==1&&!!(bits&2)));
        assert(e.plle_locked==(chip==1&&!!(bits&4)));
        assert(e.plle_sequence==(chip==1&&!!(bits&8)));
        evidence++;
    }
    for(unsigned mode=0;mode<4;mode++)
    for(unsigned n=1;n<=(mode<2?8u:3u);n++){
        struct fixture x={.s={1,7}};
        struct pr_power_evidence e={.chip=99};
        if(mode==0)x.fail_read=n;
        if(mode==1)x.change_read=n;
        if(mode==2)x.fail_snap=n;
        if(mode==3)x.change_snap=n;
        /* Initial resource sample is the reference, a change there
         * must disagree with the subsequent unmodified observations. */
        assert(!pr_power_capture_evidence(snapshot,read_reg,&x,&e)&&e.chip==99);
        failures++;
    }
    for(unsigned i=0;i<4;i++){
        struct fixture x={.s={1,7}};
        struct pr_power_evidence e={.chip=99};
        x.reg[i]=UINT32_MAX;
        assert(!pr_power_capture_evidence(snapshot,read_reg,&x,&e)&&e.chip==99);
        failures++;
    }
    printf("PCIe BDK: %u action cases (%u accepted), %u evidence cases, %u failure injections PASS\n",cases,accepted,evidence,failures);
}
