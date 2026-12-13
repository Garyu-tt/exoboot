#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#define EXO_MEAPI_WDT_EXPERIMENTAL 1
#include "../exoboot/remote/meapi_watchdog.h"
#include "../bdk/soc/meapi_wdt_evidence.h"
static unsigned arms,stops;
static enum exo_wdt4_tmr9_result arm_result=EXO_WDT4_TMR9_OK;
static enum exo_wdt4_tmr9_result stop_result=EXO_WDT4_TMR9_OK;
static enum exo_wdt4_tmr9_result arm(struct exo_wdt4_tmr9_receipt *receipt){
    ++arms;*receipt=(struct exo_wdt4_tmr9_receipt){.result=arm_result};
    return arm_result;
}
static enum exo_wdt4_tmr9_result disarm(struct exo_wdt4_tmr9_receipt *receipt){
    ++stops;*receipt=(struct exo_wdt4_tmr9_receipt){.result=stop_result};
    return stop_result;
}
static enum exo_wdt4_tmr9_result wrong_stop(
    struct exo_wdt4_tmr9_receipt *receipt){
    (void)receipt;assert(0);return EXO_WDT4_TMR9_UNCERTAIN;
}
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
static struct mw_trial_receipt receipt(uint32_t generation,enum mw_scope scope,
    enum mw_provider provider,struct wd_lease *lease,unsigned proofs){
    return (struct mw_trial_receipt){generation,lease->epoch+1,scope,
        provider,lease,proofs};
}
static void receipt_test(void){
    const struct mw_ops provider={arm,disarm},other={arm,wrong_stop};
    const struct mw_ops incomplete={arm,NULL};
    const enum mw_provider provider_id=MW_PROVIDER_WDT4_TMR9_PMCRESET;
    unsigned proof_cases=0;
    for(unsigned proofs=0;proofs<32;proofs++){
        struct mw_guard g={0};struct wd_lease lease={0};
        struct mw_trial_receipt r=receipt(1,MW_ENUM,provider_id,&lease,proofs);
        assert(!!mw_request_trial(&g,&r,provider_id,&provider,&lease)==
            (proofs==MW_TRIAL_PROOFS));
        assert(g.trial==(proofs==MW_TRIAL_PROOFS));++proof_cases;
    }
    struct mw_guard g={0};struct wd_lease lease={0},wrong_lease={0};
    struct mw_trial_receipt r=receipt(1,MW_ENUM,provider_id,&lease,MW_TRIAL_PROOFS);
    assert(mw_request_trial(&g,&r,provider_id,&provider,&lease));
    assert(!mw_request_trial(&g,&r,provider_id,&provider,&lease));
    assert(mw_begin(&g,MW_BULK,0,&provider,&lease)&&!g.armed&&!g.trial);
    assert(mw_end(&g,MW_BULK,1,&provider));
    assert(!mw_request_trial(&g,&r,provider_id,&provider,&lease));
    r=receipt(2,MW_ENUM,provider_id,&lease,MW_TRIAL_PROOFS);
    assert(mw_request_trial(&g,&r,provider_id,&provider,&lease));
    uint32_t raced=wd_acquire(&lease,WD_OWNER_USB);
    assert(raced&&wd_release(&lease,WD_OWNER_USB,raced));
    assert(mw_begin(&g,MW_ENUM,2,&provider,&lease)&&!g.armed&&!g.trial);
    assert(lease.owner==WD_OWNER_NONE&&mw_end(&g,MW_ENUM,3,&provider));

    struct mw_trial_receipt bad=receipt(3,MW_ENUM,provider_id,&lease,MW_TRIAL_PROOFS);
    bad.generation=0;
    assert(!mw_request_trial(&g,&bad,provider_id,&provider,&lease));
    bad=receipt(3,MW_NONE,provider_id,&lease,MW_TRIAL_PROOFS);
    assert(!mw_request_trial(&g,&bad,provider_id,&provider,&lease));
    bad=receipt(3,MW_ENUM,MW_PROVIDER_NONE,&lease,MW_TRIAL_PROOFS);
    assert(!mw_request_trial(&g,&bad,provider_id,&provider,&lease));
    bad=receipt(3,MW_ENUM,provider_id,&lease,MW_TRIAL_PROOFS);bad.lease_token=0;
    assert(!mw_request_trial(&g,&bad,provider_id,&provider,&lease));
    bad=receipt(3,MW_ENUM,provider_id,&lease,MW_TRIAL_PROOFS);bad.lease_token++;
    assert(!mw_request_trial(&g,&bad,provider_id,&provider,&lease));
    bad=receipt(3,MW_ENUM,provider_id,&wrong_lease,MW_TRIAL_PROOFS);
    assert(!mw_request_trial(&g,&bad,provider_id,&provider,&lease));
    bad=receipt(3,MW_ENUM,provider_id,&lease,MW_TRIAL_PROOFS);
    assert(!mw_request_trial(&g,&bad,provider_id,&incomplete,&lease));
    uint32_t held=wd_acquire(&lease,WD_OWNER_BOOT);
    bad=receipt(3,MW_ENUM,provider_id,&lease,MW_TRIAL_PROOFS);
    assert(held&&!mw_request_trial(&g,&bad,provider_id,&provider,&lease)&&
        wd_release(&lease,WD_OWNER_BOOT,held));
    lease.quarantined=1;
    bad=receipt(3,MW_ENUM,provider_id,&lease,MW_TRIAL_PROOFS);
    assert(!mw_request_trial(&g,&bad,provider_id,&provider,&lease));
    lease.quarantined=0;lease.epoch=UINT32_MAX;
    bad=(struct mw_trial_receipt){3,UINT32_MAX,MW_ENUM,provider_id,&lease,MW_TRIAL_PROOFS};
    assert(!mw_request_trial(&g,&bad,provider_id,&provider,&lease));

    lease=(struct wd_lease){0};g=(struct mw_guard){0};
    r=receipt(1,MW_ENUM,provider_id,&lease,MW_TRIAL_PROOFS);
    assert(mw_request_trial(&g,&r,provider_id,&provider,&lease));
    assert(mw_begin(&g,MW_ENUM,4,&other,&lease)&&!g.armed&&!g.trial);
    assert(mw_end(&g,MW_ENUM,5,&other));
    assert(proof_cases==32);
    puts("Watchdog receipt: 32 proof masks, scope/provider/lease identity, replay and ownership race PASS");
}
int main(void){
    evidence_test();
    receipt_test();
    struct wd_lease l={0};
    uint32_t boot=wd_acquire(&l,WD_OWNER_BOOT);
    assert(boot&&!wd_acquire(&l,WD_OWNER_USB));
    assert(!wd_release(&l,WD_OWNER_USB,boot));
    struct mw_guard blocked={0};
    const struct mw_ops provider={arm,disarm};
    struct mw_trial_receipt blocked_receipt=receipt(1,MW_ENUM,
        MW_PROVIDER_WDT4_TMR9_PMCRESET,&l,MW_TRIAL_PROOFS);
    assert(!mw_request_trial(&blocked,&blocked_receipt,
        MW_PROVIDER_WDT4_TMR9_PMCRESET,&provider,&l));
    assert(wd_release(&l,WD_OWNER_BOOT,boot));
    blocked_receipt=receipt(1,MW_ENUM,MW_PROVIDER_WDT4_TMR9_PMCRESET,
        &l,MW_TRIAL_PROOFS);
    assert(mw_request_trial(&blocked,&blocked_receipt,
        MW_PROVIDER_WDT4_TMR9_PMCRESET,&provider,&l));
    uint32_t conflict=wd_acquire(&l,WD_OWNER_BOOT);
    assert(conflict);
    assert(mw_begin(&blocked,MW_ENUM,0,&provider,&l)&&!blocked.armed&&!arms);
    assert(mw_end(&blocked,MW_ENUM,1,&provider));
    assert(wd_release(&l,WD_OWNER_BOOT,conflict));
    uint32_t usb=wd_acquire(&l,WD_OWNER_USB);
    assert(usb!=boot&&!wd_release(&l,WD_OWNER_USB,boot));
    assert(!wd_acquire(&l,WD_OWNER_BOOT)&&wd_release(&l,WD_OWNER_USB,usb));
    l.epoch=UINT32_MAX;assert(!wd_acquire(&l,WD_OWNER_BOOT));
    puts("Shared watchdog lease: conflict, stale token, quarantine and exhaustion PASS");
    struct mw_guard g={0};struct wd_lease lease={0};
    const struct mw_ops ops={arm,disarm};
    struct mw_trial_receipt trial=receipt(1,MW_BULK,
        MW_PROVIDER_WDT4_TMR9_PMCRESET,&lease,MW_TRIAL_PROOFS);
    assert(!mw_begin(&g,MW_NONE,0,&ops,&lease));
    assert(mw_begin(&g,MW_ENUM,100,&ops,&lease));
    assert(!mw_begin(&g,MW_BULK,101,&ops,&lease));
    assert(!mw_request_trial(&g,&trial,MW_PROVIDER_WDT4_TMR9_PMCRESET,
        &ops,&lease));
    assert(!mw_end(&g,MW_BULK,102,&ops));
    assert(mw_end(&g,MW_ENUM,103,&ops));
    assert(g.completed==1&&g.max_ms==3&&!g.overruns&&!arms&&!stops);
    assert(!mw_end(&g,MW_ENUM,104,&ops));
    assert(mw_request_trial(&g,&trial,MW_PROVIDER_WDT4_TMR9_PMCRESET,
        &ops,&lease));
    assert(!mw_request_trial(&g,&trial,MW_PROVIDER_WDT4_TMR9_PMCRESET,
        &ops,&lease));
    assert(mw_begin(&g,MW_BULK,0xffffff00u,&ops,&lease));
    assert(g.armed&&!g.trial&&arms==1);
    assert(g.arm_receipt.result==EXO_WDT4_TMR9_OK);
    const struct mw_ops wrong={arm,wrong_stop};
    assert(!mw_end(&g,MW_BULK,0x100u,NULL));
    assert(!mw_end(&g,MW_BULK,0x100u,&wrong));
    assert(g.armed&&!stops);
    assert(mw_end(&g,MW_BULK,0x100u,&ops));
    assert(!g.armed&&stops==1&&g.max_ms==512);
    assert(g.stop_receipt.result==EXO_WDT4_TMR9_OK);
    assert(lease.quarantined&&!wd_acquire(&lease,WD_OWNER_BOOT));
    assert(mw_begin(&g,MW_ENUM,1000,&ops,&lease));
    assert(mw_end(&g,MW_ENUM,5999,&ops));
    assert(g.overruns==0&&arms==1&&stops==1);
    assert(mw_begin(&g,MW_BULK,1000,&ops,&lease));
    assert(mw_end(&g,MW_BULK,6000,&ops));
    assert(g.overruns==1&&g.max_ms==5000);
    trial=receipt(2,MW_ENUM,MW_PROVIDER_WDT4_TMR9_PMCRESET,
        &lease,MW_TRIAL_PROOFS);
    assert(!mw_request_trial(&g,&trial,MW_PROVIDER_WDT4_TMR9_PMCRESET,
        &ops,&lease));
    assert(mw_begin(&g,MW_ENUM,0,NULL,&lease));
    assert(!g.armed&&!g.trial&&arms==1);
    assert(mw_end(&g,MW_ENUM,1,NULL));
    g.completed=g.overruns=UINT32_MAX;
    assert(mw_begin(&g,MW_BULK,0,&ops,&lease));
    assert(mw_end(&g,MW_BULK,6000,&ops));
    assert(g.completed==UINT32_MAX&&g.overruns==UINT32_MAX&&g.max_ms==6000);
    struct mw_guard failed_arm={0};struct wd_lease failed_arm_lease={0};
    struct mw_trial_receipt failed_arm_trial=receipt(1,MW_ENUM,
        MW_PROVIDER_WDT4_TMR9_PMCRESET,&failed_arm_lease,MW_TRIAL_PROOFS);
    assert(mw_request_trial(&failed_arm,&failed_arm_trial,
        MW_PROVIDER_WDT4_TMR9_PMCRESET,&ops,&failed_arm_lease));
    arm_result=EXO_WDT4_TMR9_UNCERTAIN;
    assert(!mw_begin(&failed_arm,MW_ENUM,0,&ops,&failed_arm_lease));
    assert(!failed_arm.armed&&failed_arm.scope==MW_NONE&&
        failed_arm.arm_receipt.result==EXO_WDT4_TMR9_UNCERTAIN&&
        failed_arm_lease.quarantined);
    arm_result=EXO_WDT4_TMR9_OK;

    struct mw_guard failed_stop={0};struct wd_lease failed_stop_lease={0};
    struct mw_trial_receipt failed_stop_trial=receipt(1,MW_ENUM,
        MW_PROVIDER_WDT4_TMR9_PMCRESET,&failed_stop_lease,MW_TRIAL_PROOFS);
    assert(mw_request_trial(&failed_stop,&failed_stop_trial,
        MW_PROVIDER_WDT4_TMR9_PMCRESET,&ops,&failed_stop_lease));
    assert(mw_begin(&failed_stop,MW_ENUM,0,&ops,&failed_stop_lease));
    stop_result=EXO_WDT4_TMR9_UNCERTAIN;
    assert(!mw_end(&failed_stop,MW_ENUM,1,&ops));
    assert(failed_stop.armed&&failed_stop.scope==MW_ENUM&&
        failed_stop.stop_receipt.result==EXO_WDT4_TMR9_UNCERTAIN&&
        failed_stop_lease.quarantined);
    stop_result=EXO_WDT4_TMR9_OK;
    puts("MEAPI watchdog: scope, one-shot, wraparound, threshold and saturation PASS");
    return 0;
}
