#include <assert.h>
#include <stdio.h>
#include "../exoboot/core/nyx_ab_select.h"
#include "../exoboot/core/nyx_ab_watchdog.h"
static struct ab_state records[2];
static unsigned valid_images,reads,releases,commits,fail_commit,commit_unknown;
static unsigned handles[2];
static int load(struct ab_state out[2]){
    memcpy(out,records,sizeof records);return ab_latest(&out[0],&out[1]);
}
static void *read_image(unsigned slot,const uint8_t *digest){
    assert(slot<2);++reads;
    return (valid_images&(1u<<slot))&&digest[0]==slot+1?&handles[slot]:NULL;
}
static void release(void *p){assert(p==&handles[0]||p==&handles[1]);++releases;}
static int commit(unsigned i,const struct ab_state *before,const struct ab_state *next){
    assert(i<2&&!memcmp(before,&records[i],sizeof *before));++commits;
    if(!fail_commit||commit_unknown)records[1-i]=*next;
    return fail_commit==2?-1:!fail_commit;
}
static const struct ab_boot_ops ops={load,read_image,release,commit};
static void setup(unsigned good){
    memset(records,0,sizeof records);
    struct ab_state *s=&records[0];s->magic=AB_MAGIC;s->seq=1;s->good=good;s->trial=AB_NONE;
    s->digest[good][0]=good+1;s->checksum=ab_checksum(s);
    uint8_t digest[32]={0};digest[0]=2-good;
    assert(ab_arm(&records[1],s,digest));
    valid_images=3;reads=releases=commits=fail_commit=commit_unknown=0;
}
static unsigned boot(struct ab_state *h){
    unsigned slot=77;void *p=ab_boot_select(&ops,h,&slot);
    if(!p){assert(slot==AB_NONE&&!ab_valid(h));return AB_NONE;}
    assert(slot<2&&p==&handles[slot]);return slot;
}
struct timer_sim {unsigned arms,stops,active,fail_arm,fail_stop;};
static int timer_arm(void *ctx,unsigned ms){
    struct timer_sim *t=ctx;assert(ms==AB_WD_TIMEOUT_MS&&!t->active);
    t->arms++;t->active=1;return !t->fail_arm;
}
static int timer_stop(void *ctx){
    struct timer_sim *t=ctx;assert(t->active);t->stops++;
    if(t->fail_stop)return 0;
    t->active=0;return 1;
}
static const struct ab_wd_ops timer_ops={timer_arm,timer_stop};
static void watchdog_tests(void){
    for(unsigned good=0;good<2;good++){
        struct ab_state h,next;setup(good);
        unsigned running=boot(&h),marker=0xa0+running;
        struct timer_sim t={0},other={0};struct wd_lease lease={0};
        for(unsigned p=0;p<32;p++){
            struct ab_wd_guard g={0};
            struct timer_sim sim={0};struct wd_lease sample={0};
            assert(!!ab_wd_begin(&g,&timer_ops,&sim,&h,marker,p,&sample)==(p==AB_WD_PROOFS));
            assert(sim.arms==(p==AB_WD_PROOFS));
        }
        struct ab_wd_guard g={0};
        assert(!ab_wd_begin(&g,&timer_ops,&t,&h,0xa0+good,AB_WD_PROOFS,&lease));
        assert(ab_wd_begin(&g,&timer_ops,&t,&h,marker,AB_WD_PROOFS,&lease));
        assert(!ab_wd_begin(&g,&timer_ops,&t,&h,marker,AB_WD_PROOFS,&lease));
        assert(!ab_wd_finish(&g,&timer_ops,&other,&h,marker,1));
        assert(!ab_wd_finish(&g,&timer_ops,&t,&h,marker,0));
        next=h;next.seq++;next.checksum=ab_checksum(&next);
        assert(!ab_wd_finish(&g,&timer_ops,&t,&next,marker,1));
        assert(!ab_wd_finish(&g,&timer_ops,&t,&h,0xa0+good,1));
        assert(t.active&&!t.stops&&!wd_acquire(&lease,WD_OWNER_USB));
        assert(ab_wd_finish(&g,&timer_ops,&t,&h,marker,1)&&!t.active);
        assert(!ab_wd_finish(&g,&timer_ops,&t,&h,marker,1));
        int j=ab_latest(&records[0],&records[1]);
        assert(!ab_confirm_running(&next,&records[j],&h,0xa0+good));
        assert(ab_confirm_running(&next,&records[j],&h,marker));
        assert(commit(j,&records[j],&next));
        assert(boot(&h)==running&&!ab_valid(&h));
        assert(!ab_wd_begin(&g,&timer_ops,&t,&h,marker,AB_WD_PROOFS,&lease));
        /* A simulated timeout resets volatile state, not the journal.
         * Two unconfirmed trials lead back to the verified good slot. */
        setup(good);
        for(unsigned tries=2;tries>0;tries--){
            running=boot(&h);marker=0xa0+running;
            assert(running==1-good&&h.tries==tries-1);
            g=(struct ab_wd_guard){0};t=(struct timer_sim){0};lease=(struct wd_lease){0};
            assert(ab_wd_begin(&g,&timer_ops,&t,&h,marker,AB_WD_PROOFS,&lease));
            assert(t.active&&t.arms==1&&!t.stops);
        }
        assert(boot(&h)==good&&!ab_valid(&h)&&commits==3);
        setup(good);running=boot(&h);marker=0xa0+running;
        g=(struct ab_wd_guard){0};t=(struct timer_sim){.fail_arm=1};lease=(struct wd_lease){0};
        assert(!ab_wd_begin(&g,&timer_ops,&t,&h,marker,AB_WD_PROOFS,&lease)&&g.phase==AB_WD_UNCERTAIN);
        assert(!ab_wd_begin(&g,&timer_ops,&t,&h,marker,AB_WD_PROOFS,&lease)&&t.arms==1);
        assert(lease.quarantined&&!wd_acquire(&lease,WD_OWNER_USB));
        g=(struct ab_wd_guard){0};t=(struct timer_sim){.fail_stop=1};lease=(struct wd_lease){0};
        assert(ab_wd_begin(&g,&timer_ops,&t,&h,marker,AB_WD_PROOFS,&lease));
        assert(!ab_wd_finish(&g,&timer_ops,&t,&h,marker,1)&&g.phase==AB_WD_UNCERTAIN);
        assert(!ab_wd_finish(&g,&timer_ops,&t,&h,marker,1)&&t.stops==1);
        assert(lease.quarantined&&!wd_acquire(&lease,WD_OWNER_USB));
    }
    puts("A/B watchdog contract: 64 proof masks, identity, one-shot, uncertain timer results and simulated expiry rollback PASS");
}
/* Model only. No timer registers, live storage, USB or desktop client. */
struct desktop_timer {
    uint32_t now,start,stop_delay;
    int arm_result,stop_result;
    unsigned arms,stops;
};
static uint32_t desktop_clock(void *ctx){return ((struct desktop_timer *)ctx)->now;}
static int desktop_arm(void *ctx,unsigned timeout){
    struct desktop_timer *t=ctx;
    assert(timeout==60000&&++t->arms==1);
    int j=ab_latest(&records[0],&records[1]);
    assert(j>=0&&records[j].tries==0&&records[j].trial<2&&commits==1);
    t->start=t->now;
    return t->arm_result;
}
static int desktop_stop(void *ctx){
    struct desktop_timer *t=ctx;
    assert(++t->stops==1);
    t->now+=t->stop_delay;
    return (uint32_t)(t->now-t->start)<60000?t->stop_result:0;
}
static const struct ab_wd_ops desktop_ops={desktop_arm,desktop_stop};
static void desktop_tests(void){
    for(unsigned good=0;good<2;++good){
        /* Final millisecond, exact deadline, past deadline, racing stop,
         * unknown arm, unknown stop and reset before any readiness message. */
        for(unsigned scenario=0;scenario<7;++scenario){
            setup(good);
            struct ab_state h,next;
            struct ab_wd_guard guard={0};
            struct wd_lease lease={0};
            struct desktop_timer timer={
                .now=UINT32_MAX-20000,.stop_delay=scenario==3,
                .arm_result=scenario==4?-1:1,.stop_result=scenario==5?-1:1
            };
            unsigned slot=AB_NONE;
            void *image=ab_wd_select_once(&ops,&h,&slot,&guard,&desktop_ops,
                &timer,desktop_clock,AB_WD_PROOFS,&lease);
            assert(timer.arms==1&&commits==1);
            assert(!ab_wd_select_once(&ops,&h,&slot,&guard,&desktop_ops,
                &timer,desktop_clock,AB_WD_PROOFS,&lease));
            assert(reads==2&&commits==1);
            if(scenario==4){
                assert(!image&&slot==AB_NONE&&!ab_valid(&h)&&releases==2);
                assert(guard.phase==AB_WD_UNCERTAIN&&lease.quarantined);
            }else{
                assert(image==&handles[1-good]&&slot==1-good&&ab_valid(&h)&&!h.tries);
                uint32_t marker=0xa0u+slot;
                assert(!ab_wd_finish(&guard,&desktop_ops,&timer,&h,marker,0));
                assert(!ab_wd_finish(&guard,&desktop_ops,&timer,&h,0xa0u+good,1));
                assert(timer.stops==0);
                if(scenario!=6){
                    timer.now+=scenario==1?60000:scenario==2?60001:59999;
                    int stopped=ab_wd_finish(&guard,&desktop_ops,&timer,&h,marker,1);
                    assert(stopped==(scenario==0));
                    assert(timer.stops==(scenario!=1&&scenario!=2));
                    if(stopped){
                        int j=ab_latest(&records[0],&records[1]);
                        assert(guard.phase==AB_WD_STOPPED&&lease.owner==WD_OWNER_NONE);
                        assert(ab_confirm_running(&next,&records[j],&h,marker));
                        assert(commit(j,&records[j],&next));
                    }else{
                        assert(guard.phase==AB_WD_UNCERTAIN&&lease.quarantined);
                    }
                }
            }
            /* Simulate a new IPL entry. No watchdog reset is claimed here. */
            assert(boot(&h)==(scenario==0?1-good:good));
            assert(commits==2&&!ab_valid(&h));
            int j=ab_latest(&records[0],&records[1]);
            assert(records[j].trial==AB_NONE&&records[j].digest[good][0]==good+1);
        }
        for(unsigned scenario=0;scenario<6;++scenario){
            setup(good);
            struct ab_state h;
            unsigned slot;
            struct ab_wd_guard guard={0};
            struct wd_lease lease={0};
            struct desktop_timer timer={0};
            fail_commit=scenario==5?2:scenario>=3;
            commit_unknown=scenario==4;
            void *image=ab_wd_select_once(&ops,&h,&slot,&guard,
                scenario==0?NULL:&desktop_ops,&timer,scenario==1?NULL:desktop_clock,
                scenario==2?0:AB_WD_PROOFS,&lease);
            assert(image==&handles[good]&&slot==good&&!ab_valid(&h));
            assert(!timer.arms&&!timer.stops&&commits==(scenario>=3));
            if(scenario==4){
                fail_commit=0;
                assert(boot(&h)==good&&commits==2);
            }
        }
        setup(good);
        struct ab_state h;
        unsigned slot;
        struct ab_wd_guard guard={0};
        struct wd_lease lease={0};
        struct desktop_timer timer={0};
        assert(boot(&h)==1-good&&h.tries==1);
        assert(ab_wd_select_once(&ops,&h,&slot,&guard,&desktop_ops,&timer,
            desktop_clock,AB_WD_PROOFS,&lease)==&handles[good]);
        assert(!timer.arms&&commits==2&&slot==good);
    }
    puts("Desktop A/B model: both directions, single attempt, 59999/60000/60001 ms, wrap, late disarm, missing readiness, ambiguous journal PASS");
}
int main(void){
    desktop_tests();
    watchdog_tests();
    struct ab_state h,next;
    for(unsigned good=0;good<2;good++){
        setup(good);
        assert(boot(&h)==1-good&&h.tries==1&&h.seq==3);
        assert(boot(&h)==1-good&&h.tries==0&&h.seq==4);
        assert(boot(&h)==good&&!ab_valid(&h)&&commits==3);
        int j=ab_latest(&records[0],&records[1]);
        assert(records[j].seq==5&&records[j].trial==AB_NONE);
        assert(boot(&h)==good&&commits==3);
        setup(good);assert(boot(&h)==1-good);
        j=ab_latest(&records[0],&records[1]);assert(ab_confirm(&next,&records[j],&h));
        assert(commit(j,&records[j],&next));assert(boot(&h)==1-good&&!ab_valid(&h));
        setup(good);valid_images=1u<<good;
        assert(boot(&h)==good&&commits==1&&reads==2);
        setup(good);valid_images=1u<<(1-good);
        assert(boot(&h)==AB_NONE&&commits==0&&reads==1);
        for(unsigned unknown=0;unknown<2;unknown++){
            setup(good);fail_commit=1;commit_unknown=unknown;
            assert(boot(&h)==good&&!ab_valid(&h)&&commits==1&&releases==1);
            fail_commit=0;
            assert(boot(&h)==1-good&&h.tries==1-unknown);
        }
        setup(good);records[0]=records[1];
        assert(boot(&h)==AB_NONE&&!commits&&!reads);
    }
    puts("A/B actual boot selector: both directions, two unconfirmed boots, rollback, corrupt images, ambiguous commit PASS");
}
