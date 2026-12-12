#include <assert.h>
#include <stdio.h>
#include "meapi_uphy_prepare.h"
int main(void){
    struct pr_snapshot r={2,185};
    struct pr_supply_evidence s={185,{96,64,7,10,195}};
    struct pr_fps_evidence f={185,{20,192,40,42,40}};
    struct ub_clock_evidence c={r,0};
    struct up_prep_status o={0};
    assert(up_prep_evaluate(&r,&s,&f,&c,&o));
    assert(o.obstacles==(UP_PREP_LDO1_SELECTOR|UP_PREP_LDO1_MODE|
        UP_PREP_LDO1_POK|UP_PREP_CLOCK|UP_PREP_SHARED_RESET|UP_PREP_PRIVATE));
    assert(o.sd3_fps==0&&o.ldo1_fps==3);
    r.flags=s.flags=f.flags=c.resource.flags=63;
    s.raw[PR_LDO1_CFG]=200;s.raw[PR_LDO1_CFG2]=8;c.raw=256;
    assert(up_prep_evaluate(&r,&s,&f,&c,&o)&&!o.obstacles);
    unsigned cases=0;
    for(unsigned source=0;source<4;source++)
      for(unsigned ld=0;ld<4;ld++)
        for(unsigned mode=0;mode<4;mode++)
          for(unsigned flags=0;flags<256;flags++){
            r.flags=s.flags=f.flags=c.resource.flags=flags;
            f.raw[PR_FPS_SD3]=source<<6;f.raw[PR_FPS_LDO1]=ld<<6;
            s.raw[PR_SD3_CFG]=mode<<4;s.raw[PR_LDO1_CFG]=(mode<<6)|8;
            assert(up_prep_evaluate(&r,&s,&f,&c,&o));
            assert(!!(o.obstacles&UP_PREP_SD3_MODE)==(source==3&&mode!=3));
            assert(!!(o.obstacles&UP_PREP_LDO1_FPS)==(ld!=3));
            assert(!!(o.obstacles&UP_PREP_LDO1_MODE)==(ld==3&&mode!=3));
            assert(!!(o.obstacles&UP_PREP_SHARED_RESET)==!!(flags&192));
            assert(!!(o.obstacles&UP_PREP_PRIVATE)==((flags&63)!=63));
            cases++;
          }
    o.obstacles=0x1234;c.resource.flags^=1;
    assert(!up_prep_evaluate(&r,&s,&f,&c,&o)&&o.obstacles==0x1234);
    c.resource=r;c.raw=UINT32_MAX;
    assert(!up_prep_evaluate(&r,&s,&f,&c,&o)&&o.obstacles==0x1234);
    printf("UPHY preparation dependency model: live sample, reference sample, %u combinations, invalid evidence PASS\n",cases);
}
