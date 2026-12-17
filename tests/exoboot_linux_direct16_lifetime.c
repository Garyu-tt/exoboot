/* SPDX-License-Identifier: GPL-2.0-only */
/* Test-only independent provider. All addresses are numbers. Each case
 * starts in a fresh process so quarantine cannot be reset by the test. */
#include "../exoboot/remote/linux_direct16_lifetime.h"
#include "exoboot_linux_direct16_fragments.h"
#include "exoboot_linux_direct16_preflight_fixture.h"
#include <libs/fatfs/diskio.h>
#include <libs/fatfs/ff.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>

/* Instrumented builds can retain ram_disk_deinit. No lease transition may
 * mount, unmount or reconfigure the disk, including failure recovery. */
FRESULT f_mount(FATFS *fs,const TCHAR *path,BYTE opt)
{
    (void)fs; (void)path; (void)opt;
    __builtin_trap();
}
DRESULT disk_set_info(BYTE drive,BYTE cmd,void *buf)
{
    (void)drive; (void)cmd; (void)buf;
    __builtin_trap();
}

enum mode { GOOD, EMPTY, DECLINE, NO_POOL, POWERED_DOMAIN, PARTIAL_RESET, CPU_UNKNOWN, CPUG_MISMATCH,
    TTBR_ZERO, TTBR_UNALIGNED, TTBR_BELOW, TTBR_GUARD, TTBR_HIGH, EARLY_RELEASE_FAIL,
    START_REFUSED,
    START_UNCERTAIN, BAD_START, TIMEOUT, STOP_UNKNOWN, LOST_HOLD, STOP_FAIL,
    FALSE_STOP, INVALIDATE_FAIL, SNAPSHOT_FAIL, WRONG_PAGE, RELEASE_FAIL, RELEASE_INVALID,
    FRAGMENT_SHORT, FRAGMENT_PREFLIGHT, FRAGMENT_HALT, FRAGMENT_FOREIGN, FRAGMENT_LOSS };
enum boundary { AFTER_ACQUIRE=1, AFTER_POWER, AFTER_ACCEPT, BEFORE_START, BEFORE_POLL,
    AFTER_POLL, AFTER_STOP, AFTER_INVALIDATE, BEFORE_SNAPSHOT, AFTER_SNAPSHOT, BEFORE_RELEASE };
struct fixture {
    unsigned mode,step,ticket,starts,stops,invalidates,snapshots,releases;
    unsigned loss,checks,sampled,lost;
    int acquired,held_result;
    const struct exo_ld16_session *session;
    struct skr_r228_profile13_physical_span runs[17];
};
static const uint64_t gen=UINT64_C(0x100000011);
static void check(struct fixture *f)
{
    assert(ld16_drivers_pinned(f->ticket) && ld16_se_submissions_blocked());
    assert(!ld16_drivers_unpin(f->ticket) && !ram_disk_guard_end(f->ticket));
    const struct exo_ld16_plan *plan=&f->session->plan;
    if (plan->bank_count) {
        assert(ld16_banks_busy() && ld16_banks_held(f->ticket,plan->banks,plan->bank_count));
        assert(!ld16_banks_held(f->ticket+1,plan->banks,plan->bank_count));
        assert(!ld16_banks_pin(f->ticket,plan->banks,plan->bank_count));
        struct exo_ld16_bank changed[EXO_LD16_MAX_BANKS];
        memcpy(changed,plan->banks,plan->bank_count*sizeof changed[0]);
        changed[plan->bank_count-1].backing_physical+=SZ_2M;
        assert(!ld16_banks_held(f->ticket,changed,plan->bank_count));
    } else assert(!ld16_banks_busy());
}
static int acquire(void *ctx,unsigned ticket,struct exo_ld16_allocation *a)
{
    static const struct skr_r228_profile13_physical_span whole={
        UINT64_C(0x100000000),UINT64_C(0x180000000)};
    struct fixture *f=ctx;check(f);
    assert(f->ticket==ticket && f->step++==0);
    if (f->mode==EMPTY) return 0;
    f->acquired=1;
    a->generation=gen;
    switch (f->mode) {
    case TTBR_ZERO: a->ttbr0=0; break;
    case TTBR_UNALIGNED: a->ttbr0=0xb0229001; break;
    case TTBR_BELOW: a->ttbr0=0xb0203000; break;
    case TTBR_GUARD: a->ttbr0=0xb02fb000; break;
    case TTBR_HIGH: a->ttbr0=UINT64_C(0x1b0229000); break;
    default: a->ttbr0=0xb0229000; break;
    }
    for (unsigned i=0;i<32;++i) a->digest[i]=i+1;
    a->pool=(struct exo_ld16_pool){
        .allocated=&whole,.allocated_count=f->mode==NO_POOL?0:1,.dram_end=whole.end,
        .kernel={0xb4000000,15128968,SZ_32M},.initramfs={0xb6000000,209,SZ_2M}
    };
    if (f->mode>=FRAGMENT_SHORT) {
        ld16_fragmented_pool(&a->pool,f->runs);
        if (f->mode==FRAGMENT_SHORT) f->runs[1].end-=SZ_2M;
    }
    return 1;
}
static int held(void *ctx,unsigned ticket,uint64_t generation,const uint8_t *digest)
{
    struct fixture *f=ctx;check(f);
    assert(f->acquired && ticket==f->ticket && generation==gen);
    for (unsigned i=0;i<32;++i) assert(digest[i]==i+1);
    /* Match each check to the last operation. The two checks on either
     * side of a transaction step may share the same operation number. */
    if (f->mode==FRAGMENT_LOSS && !f->lost) {
        static const unsigned steps[]={0,1,1,2,3,4,5,6,7,7,8,8};
        _Static_assert(sizeof steps/sizeof steps[0]==BEFORE_RELEASE+1,"held transitions");
        ++f->checks;
        assert(f->checks<=BEFORE_RELEASE && f->step==steps[f->checks]);
        assert(f->sampled==(f->checks>=AFTER_POWER));
        if (f->checks==f->loss) {
            /* A single lost observation must latch quarantine even if the
             * provider would report success on a later call. */
            f->lost=1;
            return f->held_result;
        }
    }
    if (f->mode==LOST_HOLD && f->step==5) {
        f->lost=1;
        return 0;
    }
    return 1;
}
static int power_sample(void *ctx,uint32_t *clocks,uint32_t *rails,uint32_t *cpu)
{
    struct fixture *f=ctx;check(f);
    assert(!f->lost && !f->sampled++);
    assert((f->mode<TTBR_ZERO || f->mode>TTBR_HIGH) && f->mode!=FRAGMENT_SHORT);
    *clocks=13; /* B102 samples had DISP1, HOST1X and VIC enabled. */
    *rails=f->mode==POWERED_DOMAIN?2:0;
    /* Isolate the reset mismatch from the separate C0NC veto. Omit the
     * field entirely in CPU_UNKNOWN to exercise the initial sentinel. */
    if (f->mode!=CPU_UNKNOWN)
        *cpu=f->mode==PARTIAL_RESET?17:f->mode==CPUG_MISMATCH?95:31;
    return 1;
}
/* Exercise the unchanged Nyx veto separately from synthetic CPU cases.
 * Build the observation from the fixture's allocations, never the request. */
static int check_fragmented(struct fixture *f,const struct exo_ld16_plan *plan)
{
    struct exo_ld16_receipt receipts[EXO_LD16_FIXED_SPANS+16]={
        {0xb0200000,SZ_2M,1},{0xb0400000,SZ_8M,1},
        {0xb4000000,SZ_32M,1},{0xb6000000,SZ_2M,1}
    };
    assert(plan->bank_count==16);
    for (unsigned i=0;i<16;++i) {
        const struct skr_r228_profile13_physical_span r=f->runs[16-i];
        assert(plan->banks[i].backing_physical==r.begin && plan->banks[i].bytes==r.end-r.begin);
        receipts[EXO_LD16_FIXED_SPANS+i]=(struct exo_ld16_receipt){r.begin,r.end-r.begin,1};
    }
    struct exo_ld16_exclusions geometry;
    assert(exo_ld16_check_geometry(plan,&empty,NULL,0,&geometry)==EXO_LD16_MATCH);
    if (f->mode!=FRAGMENT_PREFLIGHT) return 1;
    struct exo_ld16_observation owner={
        .generation=gen,.ram_disk_exclusive=1,.chainloader_inactive=1,
        .owned=receipts,.owned_count=sizeof receipts/sizeof receipts[0]
    };
    for (unsigned i=0;i<32;++i) owner.digest[i]=i+1;
    enum exo_ld16_check rc=exo_ld16_preflight(plan,&empty,&owner);
    assert(rc==EXO_LD16_RANGE && seen==(2|4|8|16));
    return rc==EXO_LD16_MATCH;
}
static int accept(void *ctx,const struct exo_ld16_plan *plan)
{
    struct fixture *f=ctx;check(f);
    assert(!f->lost && f->step++==1);
    if (f->mode>=FRAGMENT_SHORT) return check_fragmented(f,plan);
    assert(plan->bank_count==1 &&
        plan->banks[0].backing_physical==UINT64_C(0x100000000) &&
        plan->banks[0].bytes==EXO_LD16_MIN_RAM);
    return f->mode!=DECLINE && f->mode!=EARLY_RELEASE_FAIL;
}
static int publish(void *ctx,const uint8_t *src,size_t n)
{
    struct fixture *f=ctx;check(f);
    assert(!f->lost);
    assert(f->step++==2 && n==4096 && fwrite(src,1,n,stdout)==n && !fflush(stdout));
    return 1;
}
static enum exo_p0_ccplex_result start(void *ctx,struct exo_p0_ccplex_report *r)
{
    struct fixture *f=ctx;check(f);
    assert(!f->lost && !f->starts++ && f->step++==3);
    if (f->mode==START_REFUSED) {
        r->failures=EXO_P0_CCPLEX_FAIL_PREFLIGHT;
        return r->result=EXO_P0_CCPLEX_REFUSED;
    }
    r->mutations=1;
    r->release_attempted=1;
    if (f->mode==START_UNCERTAIN) return r->result=EXO_P0_CCPLEX_UNCERTAIN;
    if (f->mode!=BAD_START) r->phase=EXO_P0_CCPLEX_RUNNING;
    return r->result=EXO_P0_CCPLEX_OK;
}
static int poll(void *ctx)
{
    struct fixture *f=ctx;check(f);assert(!f->lost && f->step++==4);
    return f->mode==TIMEOUT?0:f->mode==STOP_UNKNOWN?-1:1;
}
static enum exo_p0_ccplex_result stop(void *ctx,struct exo_p0_ccplex_report *r)
{
    struct fixture *f=ctx;check(f);assert(f->acquired && !f->stops++);
    assert(f->step==(f->mode==BAD_START || f->loss==BEFORE_POLL?4u:5u));
    f->step=6;
    r->mutations=6;
    r->stop_attempted=1;
    if (f->mode==STOP_FAIL) return r->result=EXO_P0_CCPLEX_UNCERTAIN;
    if (f->mode!=FALSE_STOP) r->phase=EXO_P0_CCPLEX_STOPPED;
    return r->result=EXO_P0_CCPLEX_OK;
}
static int invalidate(void *ctx)
{
    struct fixture *f=ctx;check(f);
    assert(!f->lost && !f->session->quarantine && !f->invalidates++);
    assert(f->step++==6 && f->stops==1);
    return f->mode!=INVALIDATE_FAIL;
}
static int snapshot(void *ctx,uint8_t *page,size_t n)
{
    struct fixture *f=ctx;check(f);
    assert(!f->lost && !f->session->quarantine && !f->snapshots++);
    assert(f->step++==7 && f->stops==1);
    if (f->mode==SNAPSHOT_FAIL) return 0;
    assert(n==4096 && fread(page,1,n,stdin)==n && fgetc(stdin)==EOF);
    if (f->mode==WRONG_PAGE) page[0]^=1;
    return 1;
}
static int release(void *ctx,unsigned ticket,uint64_t generation)
{
    struct fixture *f=ctx;check(f);
    assert(!f->lost && !f->session->released && !f->session->terminal);
    assert(f->acquired && !f->releases++ && f->ticket==ticket && generation==gen);
    assert(f->step<3 || f->mode==START_REFUSED || (f->step==8 && f->stops==1));
    if (f->mode==EARLY_RELEASE_FAIL) return -1;
    if (f->mode==RELEASE_FAIL) return 0;
    if (f->mode==RELEASE_INVALID) return 2;
    f->acquired=0;
    return 1;
}
int main(int argc,char **argv)
{
    static const struct exo_ld16_provider ops={
        acquire,held,power_sample,accept,publish,start,poll,stop,invalidate,snapshot,release
    };
    unsigned mode=0;
    if (argc==3) mode=FRAGMENT_LOSS;
    else assert(argc==2 && sscanf(argv[1],"%u",&mode)==1 && mode<FRAGMENT_LOSS);
    struct fixture f={.mode=mode,.ticket=ram_disk_guard_begin()};
    if (mode==FRAGMENT_LOSS) {
        assert(sscanf(argv[1],"%u",&f.loss)==1 && f.loss>=AFTER_ACQUIRE && f.loss<=BEFORE_RELEASE);
        assert(sscanf(argv[2],"%d",&f.held_result)==1 && f.held_result!=1);
    }
    struct exo_ld16_session session={.provider=&ops,.context=&f};
    f.session=&session;
    if (mode==GOOD) {
        for (unsigned rails=0; rails<8; ++rails)
            for (unsigned cpu=0; cpu<128; ++cpu)
                for (unsigned clk=0; clk<2; ++clk)
                    assert(!exo_ld16_power_conflict(13u|(clk<<6),rails,cpu)==
                        (!rails && !clk && (cpu==31 || cpu==63)));
        assert(exo_ld16_power_conflict(13,2,17));
        assert(exo_ld16_power_conflict(128,0,31));
        assert(exo_ld16_power_conflict(0,0,159));
        assert(exo_ld16_power_conflict(0,UINT32_MAX,63));
    }
    assert(exo_ld16_ttbr0_valid(0xb0204000) && exo_ld16_ttbr0_valid(0xb02fa000));
    assert(f.ticket && ld16_drivers_pin(f.ticket));
    assert(!exo_ld16_run_fenced(&session,f.ticket) && !session.ticket);
    int safe=ld16_with_fence(f.ticket,exo_ld16_run_fenced,&session);
    const int clean=mode<=TTBR_HIGH || mode==START_REFUSED || mode==TIMEOUT ||
        mode==WRONG_PAGE || (mode>=FRAGMENT_SHORT && mode<FRAGMENT_LOSS);
    assert(safe==clean && session.quarantine==!clean &&
        session.terminal==(mode==GOOD || mode==FRAGMENT_HALT));
    if (mode==FRAGMENT_LOSS) {
        assert(f.lost && f.checks==f.loss && f.starts==(f.loss>=BEFORE_POLL));
        assert(f.stops==f.starts && session.result.cpu_stopped==f.starts);
        assert(f.invalidates==(f.loss>=AFTER_INVALIDATE));
        assert(f.snapshots==(f.loss>=AFTER_SNAPSHOT));
        assert(!f.releases && !session.terminal);
    } else {
        assert(f.stops==(mode==GOOD || (mode>=BAD_START && mode<=RELEASE_INVALID) ||
            mode==FRAGMENT_HALT || mode==FRAGMENT_FOREIGN));
    }
    if (mode==BAD_START || mode==LOST_HOLD) assert(!f.invalidates && !f.snapshots);
    assert(session.released==(clean && mode!=EMPTY));
    assert(f.releases==(session.released || mode==EARLY_RELEASE_FAIL ||
                       mode==RELEASE_FAIL || mode==RELEASE_INVALID));
    if (mode>=POWERED_DOMAIN && mode<=TTBR_HIGH)
        assert(f.step==1 && !f.starts && !f.stops && !f.snapshots && !f.invalidates);
    if (mode==TIMEOUT) assert(session.result.outcome==LINUX_DIRECT14_TX_POLL_FAILED);
    if (mode==FRAGMENT_SHORT) assert(f.step==1 && !session.layout.bank_count);
    if (mode==FRAGMENT_PREFLIGHT) assert(f.step==2 && !session.result.cpu_started);
    if (mode==FRAGMENT_HALT || mode==FRAGMENT_FOREIGN)
        assert(f.step==8 && session.result.outcome==LINUX_DIRECT14_TX_COMPLETE &&
            session.result.cpu_stopped && session.result.snapshot_ready);
    if (clean) {
        assert(!ld16_se_submissions_blocked() && !f.acquired && !ld16_banks_busy());
        assert(ld16_drivers_unpin(f.ticket) && ram_disk_guard_end(f.ticket));
    } else {
        check(&f);
        assert(f.acquired && !session.released);
        assert(!ld16_with_fence(f.ticket,exo_ld16_run_fenced,&session));
        assert(f.acquired);
    }
    fprintf(stderr,"case=%u start=%u stop=%u invalidate=%u snapshot=%u release_calls=%u "
            "released=%u retained=%d quarantined=%u terminal=%u PASS\n",
            mode,f.starts,f.stops,f.invalidates,f.snapshots,f.releases,session.released,
            f.acquired,session.quarantine,session.terminal);
    return 0;
}
