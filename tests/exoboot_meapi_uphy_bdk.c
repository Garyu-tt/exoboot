#include <assert.h>
#include <stdio.h>
#include "meapi_uphy_bdk.h"
#include "meapi_uphy_clock.h"
struct clock_sim {unsigned calls,fail,change;};
static int snap(void *p,struct pr_snapshot *s){
    struct clock_sim *c=p;if(++c->calls==c->fail)return 0;
    *s=(struct pr_snapshot){2,c->calls==c->change?63u:185u};return 1;
}
static int raw(void *p,uint32_t *v){
    struct clock_sim *c=p;if(++c->calls==c->fail)return 0;
    *v=c->calls==c->change?0x102:0x103;return 1;
}
int main(void){
    struct clock_sim c={0};struct ub_clock_evidence e={0};
    assert(ub_clock_capture(snap,raw,&c,&e)&&e.raw==0x103&&e.resource.flags==185);
    for(unsigned i=1;i<=5;i++){
        c=(struct clock_sim){.fail=i};e.raw=42;
        assert(!ub_clock_capture(snap,raw,&c,&e)&&e.raw==42);
    }
    for(unsigned i=1;i<=5;i++){
        c=(struct clock_sim){.change=i};e.raw=42;
        assert(!ub_clock_capture(snap,raw,&c,&e)&&e.raw==42);
    }
    for(unsigned i=0;i<512;i++)assert(ub_clock_gate_enabled(i)==!!(i&256));
    assert(!ub_clock_gate_enabled(UINT32_MAX));
    puts("UPHY management clock: capture, 10 fault cases, 512 gate patterns PASS");
    for(unsigned chip=0;chip<4;chip++)
        for(unsigned f=0;f<256;f++)
            for(unsigned p=0;p<128;p++){
                struct pr_snapshot s={chip,f};
                assert(ub_bdk_admit(&s,p)==(chip==2&&f==63&&p==63));
            }
    assert(!ub_bdk_admit(0,63));
    puts("BDK admission: 131072 combinations PASS");
    return 0;
}
