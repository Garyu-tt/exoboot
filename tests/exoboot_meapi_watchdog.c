#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include "../exoboot/remote/meapi_watchdog.h"
#include "../bdk/soc/meapi_wdt_evidence.h"
static unsigned arms,stops;
static void arm(void){++arms;}
static void disarm(void){++stops;}
static void wrong_stop(void){assert(0);}
struct sim {unsigned calls,fail,change;};
static int observe(void *ctx,enum wd_observation_reg r,uint32_t *v){
    struct sim *s=ctx;++s->calls;if(s->calls==s->fail)return 0;
    *v=(r==WD_OBS_PTV?0xc0000020u:0x8019u)^(s->calls==s->change);
    return 1;
}
static void evidence_test(void){
    struct sim s={0};struct wd_observation e={0};
    assert(wd_observe(observe,&s,&e)&&e.ptv==0xc0000020u&&e.config==0x8019u);
    for(unsigned i=1;i<=4;i++){
        s=(struct sim){.fail=i};e.ptv=42;
        assert(!wd_observe(observe,&s,&e)&&e.ptv==42);
        s=(struct sim){.change=i};
        assert(!wd_observe(observe,&s,&e)&&e.ptv==42);
    }
    puts("WDT register evidence: 4 read faults and 4 inconsistent observations PASS");
}
int main(void){
    evidence_test();
    struct wd_lease l={0};
    uint32_t boot=wd_acquire(&l,WD_OWNER_BOOT);
    assert(boot&&!wd_acquire(&l,WD_OWNER_USB));
    assert(!wd_release(&l,WD_OWNER_USB,boot));
    struct mw_guard blocked={0};
    const struct mw_ops provider={arm,disarm};
    assert(mw_request_trial(&blocked,true));
    assert(mw_begin(&blocked,MW_ENUM,0,&provider,&l)&&!blocked.armed&&!arms);
    assert(mw_end(&blocked,MW_ENUM,1,&provider));
    assert(wd_release(&l,WD_OWNER_BOOT,boot));
    uint32_t usb=wd_acquire(&l,WD_OWNER_USB);
    assert(usb!=boot&&!wd_release(&l,WD_OWNER_USB,boot));
    assert(!wd_acquire(&l,WD_OWNER_BOOT)&&wd_release(&l,WD_OWNER_USB,usb));
    l.epoch=UINT32_MAX;assert(!wd_acquire(&l,WD_OWNER_BOOT));
    puts("Shared watchdog lease: conflict, stale token, quarantine and exhaustion PASS");
    struct mw_guard g={0};struct wd_lease lease={0};
    const struct mw_ops ops={arm,disarm};
    assert(!mw_request_trial(&g,false));
    assert(!mw_begin(&g,MW_NONE,0,&ops,&lease));
    assert(mw_begin(&g,MW_ENUM,100,&ops,&lease));
    assert(!mw_begin(&g,MW_BULK,101,&ops,&lease));
    assert(!mw_request_trial(&g,true));
    assert(!mw_end(&g,MW_BULK,102,&ops));
    assert(mw_end(&g,MW_ENUM,103,&ops));
    assert(g.completed==1&&g.max_ms==3&&!g.overruns&&!arms&&!stops);
    assert(!mw_end(&g,MW_ENUM,104,&ops));
    assert(mw_request_trial(&g,true));
    assert(!mw_request_trial(&g,true));
    assert(mw_begin(&g,MW_BULK,0xffffff00u,&ops,&lease));
    assert(g.armed&&!g.trial&&arms==1);
    const struct mw_ops wrong={arm,wrong_stop};
    assert(!mw_end(&g,MW_BULK,0x100u,NULL));
    assert(!mw_end(&g,MW_BULK,0x100u,&wrong));
    assert(g.armed&&!stops);
    assert(mw_end(&g,MW_BULK,0x100u,&ops));
    assert(!g.armed&&stops==1&&g.max_ms==512);
    assert(lease.quarantined&&!wd_acquire(&lease,WD_OWNER_BOOT));
    assert(mw_begin(&g,MW_ENUM,1000,&ops,&lease));
    assert(mw_end(&g,MW_ENUM,5999,&ops));
    assert(g.overruns==0&&arms==1&&stops==1);
    assert(mw_begin(&g,MW_BULK,1000,&ops,&lease));
    assert(mw_end(&g,MW_BULK,6000,&ops));
    assert(g.overruns==1&&g.max_ms==5000);
    assert(mw_request_trial(&g,true));
    assert(mw_begin(&g,MW_ENUM,0,NULL,&lease));
    assert(!g.armed&&!g.trial&&arms==1);
    assert(mw_end(&g,MW_ENUM,1,NULL));
    g.completed=g.overruns=UINT32_MAX;
    assert(mw_begin(&g,MW_BULK,0,&ops,&lease));
    assert(mw_end(&g,MW_BULK,6000,&ops));
    assert(g.completed==UINT32_MAX&&g.overruns==UINT32_MAX&&g.max_ms==6000);
    puts("MEAPI watchdog: scope, one-shot, wraparound, threshold and saturation PASS");
    return 0;
}
