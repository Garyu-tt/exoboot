/* SPDX-License-Identifier: GPL-2.0-only */
/* Test-only independent provider. All addresses are numbers. Each case
 * starts in a fresh process so quarantine cannot be reset by the test. */
#include "../exoboot/remote/linux_direct16_lifetime.h"
#include "../bdk/storage/ramdisk.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

enum mode { GOOD, EMPTY, DECLINE, NO_POOL, POWERED_DOMAIN,
    TTBR_ZERO, TTBR_UNALIGNED, TTBR_BELOW, TTBR_GUARD, TTBR_HIGH, EARLY_RELEASE_FAIL,
    START_REFUSED,
    START_UNCERTAIN, BAD_START, TIMEOUT, STOP_UNKNOWN, LOST_HOLD, STOP_FAIL,
    FALSE_STOP, INVALIDATE_FAIL, SNAPSHOT_FAIL, WRONG_PAGE, RELEASE_FAIL, RELEASE_INVALID, COUNT };
struct fixture {
    unsigned mode,step,ticket,stops,releases;
    int acquired;
    const struct exo_ld16_session *session;
};
static const uint64_t gen=UINT64_C(0x100000011);
static void check(struct fixture *f)
{
    assert(ld16_drivers_pinned(f->ticket) && ld16_se_submissions_blocked());
    assert(!ld16_drivers_unpin(f->ticket) && !ram_disk_guard_end(f->ticket));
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
    return 1;
}
static int held(void *ctx,unsigned ticket,uint64_t generation,const uint8_t *digest)
{
    struct fixture *f=ctx;check(f);
    assert(f->acquired && ticket==f->ticket && generation==gen);
    for (unsigned i=0;i<32;++i) assert(digest[i]==i+1);
    return !(f->mode==LOST_HOLD && f->step==5);
}
static int power_sample(void *ctx,uint32_t *clocks,uint32_t *rails)
{
    struct fixture *f=ctx;check(f);
    assert(f->mode<TTBR_ZERO || f->mode>TTBR_HIGH);
    *clocks=13; /* B102 samples had DISP1, HOST1X and VIC enabled. */
    *rails=f->mode==POWERED_DOMAIN?2:0;
    return 1;
}
static int accept(void *ctx,const struct exo_ld16_plan *plan)
{
    struct fixture *f=ctx;check(f);
    assert(f->step++==1 && plan->bank_count==1 &&
        plan->banks[0].backing_physical==UINT64_C(0x100000000) &&
        plan->banks[0].bytes==EXO_LD16_MIN_RAM);
    return f->mode!=DECLINE && f->mode!=EARLY_RELEASE_FAIL;
}
static int publish(void *ctx,const uint8_t *src,size_t n)
{
    struct fixture *f=ctx;check(f);
    assert(f->step++==2 && n==4096 && fwrite(src,1,n,stdout)==n && !fflush(stdout));
    return 1;
}
static enum exo_p0_ccplex_result start(void *ctx,struct exo_p0_ccplex_report *r)
{
    struct fixture *f=ctx;check(f);assert(f->step++==3);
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
    struct fixture *f=ctx;check(f);assert(f->step++==4);
    return f->mode==TIMEOUT?0:f->mode==STOP_UNKNOWN?-1:1;
}
static enum exo_p0_ccplex_result stop(void *ctx,struct exo_p0_ccplex_report *r)
{
    struct fixture *f=ctx;check(f);assert(f->acquired && !f->stops++);
    assert(f->step==(f->mode==BAD_START?4u:5u));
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
    assert(f->step++==6 && f->stops==1);
    return f->mode!=INVALIDATE_FAIL;
}
static int snapshot(void *ctx,uint8_t *page,size_t n)
{
    struct fixture *f=ctx;check(f);assert(f->step++==7 && f->stops==1);
    if (f->mode==SNAPSHOT_FAIL) return 0;
    assert(n==4096 && fread(page,1,n,stdin)==n && fgetc(stdin)==EOF);
    if (f->mode==WRONG_PAGE) page[0]^=1;
    return 1;
}
static int release(void *ctx,unsigned ticket,uint64_t generation)
{
    struct fixture *f=ctx;check(f);
    assert(!f->session->released && !f->session->terminal);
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
    assert(argc==2 && sscanf(argv[1],"%u",&mode)==1 && mode<COUNT);
    struct fixture f={.mode=mode,.ticket=ram_disk_guard_begin()};
    struct exo_ld16_session session={.provider=&ops,.context=&f};
    f.session=&session;
    assert(exo_ld16_ttbr0_valid(0xb0204000) && exo_ld16_ttbr0_valid(0xb02fa000));
    assert(f.ticket && ld16_drivers_pin(f.ticket));
    assert(!exo_ld16_run_fenced(&session,f.ticket) && !session.ticket);
    int safe=ld16_with_fence(f.ticket,exo_ld16_run_fenced,&session);
    const int clean=mode<=TTBR_HIGH || mode==START_REFUSED || mode==TIMEOUT || mode==WRONG_PAGE;
    assert(safe==clean && session.quarantine==!clean && session.terminal==(mode==GOOD));
    assert(f.stops==(mode==GOOD || mode>=BAD_START));
    assert(session.released==(clean && mode!=EMPTY));
    assert(f.releases==(session.released || mode==EARLY_RELEASE_FAIL ||
                       mode==RELEASE_FAIL || mode==RELEASE_INVALID));
    if (mode==POWERED_DOMAIN || (mode>=TTBR_ZERO && mode<=TTBR_HIGH)) assert(f.step==1);
    if (mode==TIMEOUT) assert(session.result.outcome==LINUX_DIRECT14_TX_POLL_FAILED);
    if (clean) {
        assert(!ld16_se_submissions_blocked() && !f.acquired);
        assert(ld16_drivers_unpin(f.ticket) && ram_disk_guard_end(f.ticket));
    } else {
        check(&f);
        assert(f.acquired && !session.released);
        assert(!ld16_with_fence(f.ticket,exo_ld16_run_fenced,&session));
        assert(f.acquired);
    }
    fprintf(stderr,"case=%u stop=%u release_calls=%u released=%u retained=%d "
            "quarantined=%u terminal=%u PASS\n",mode,f.stops,f.releases,session.released,
            f.acquired,session.quarantine,session.terminal);
    return 0;
}
