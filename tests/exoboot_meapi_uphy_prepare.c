#include <assert.h>
#include <stdio.h>
#include "meapi_uphy_prepare.h"
struct capture_sim {unsigned count,fail,change;};
static int capture_tick(struct capture_sim *s){
    ++s->count;return s->count!=s->fail;
}
static int capture_resource(void *ctx,struct pr_snapshot *v){
    struct capture_sim *s=ctx;
    if(!capture_tick(s))return 0;
    *v=(struct pr_snapshot){2,s->count==s->change?63u:185u};return 1;
}
static int capture_supply(void *ctx,enum pr_supply_reg reg,uint8_t *v){
    struct capture_sim *s=ctx;const uint8_t raw[]={96,64,7,10,195};
    if(!capture_tick(s))return 0;
    *v=raw[reg]^(s->count==s->change);return 1;
}
static int capture_fps(void *ctx,enum pr_fps_reg reg,uint8_t *v){
    struct capture_sim *s=ctx;const uint8_t raw[]={20,192,40,42,40};
    if(!capture_tick(s))return 0;
    *v=raw[reg]^(s->count==s->change);return 1;
}
static int capture_clock(void *ctx,uint32_t *v){
    struct capture_sim *s=ctx;
    if(!capture_tick(s))return 0;
    *v=s->count==s->change?256:0;return 1;
}
static void test_capture(void){
    const struct up_prep_ops ops={capture_resource,capture_supply,capture_fps,capture_clock};
    struct capture_sim sim={0};struct up_prep_sample got={0};
    assert(up_prep_capture(&ops,&sim,&got)&&sim.count==33&&got.status.obstacles==252);
    for(unsigned i=1;i<=33;i++){
        sim=(struct capture_sim){.fail=i};got.status.obstacles=1234;
        assert(!up_prep_capture(&ops,&sim,&got)&&got.status.obstacles==1234);
        sim=(struct capture_sim){.change=i};
        assert(!up_prep_capture(&ops,&sim,&got)&&got.status.obstacles==1234);
    }
    puts("Combined UPHY capture: 33 read failures and 33 inconsistent samples PASS");
}
int main(void){
    test_capture();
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
