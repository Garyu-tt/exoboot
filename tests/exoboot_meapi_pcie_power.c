/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../bdk/net/meapi_pcie_power.h"
struct fixture {
    struct pr_snapshot s;
    unsigned calls,reads,waits,delay,pending,change_at,fail_at,reject_at,unknown_at;
    uint32_t next;
    enum pr_power_action history[8];
};
static const uint32_t mask[]={PR_POWER_ON,PR_AFI_CLOCK,PR_PCIE_CLOCK,
    PR_PCIE_CLOCK,PR_AFI_CLOCK,PR_POWER_ON};
static int snapshot(void *ctx,struct pr_snapshot *out)
{
    struct fixture *f=ctx;
    if(++f->reads==f->fail_at)return 0;
    if(f->pending&&!--f->pending)f->s.flags=f->next;
    *out=f->s;
    if(f->reads==f->change_at)out->flags^=PR_UPHY_RESET;
    return 1;
}
static enum pr_power_ack apply(void *ctx,enum pr_power_action a)
{
    struct fixture *f=ctx;
    assert((unsigned)a<6&&f->calls<8);
    f->history[f->calls++]=a;
    assert((f->s.flags&PR_POWER_COLD)==PR_POWER_COLD);
    assert(!(f->s.flags&(PR_PADCTL_RESET|PR_UPHY_RESET)));
    if(f->calls==f->reject_at)return PR_POWER_REJECTED;
    if(f->calls==f->unknown_at)return PR_POWER_UNKNOWN;
    if(a<3)f->next=f->s.flags|mask[a];
    else f->next=f->s.flags&~mask[a];
    if(f->delay)f->pending=f->delay;else f->s.flags=f->next;
    return PR_POWER_APPLIED;
}
static void wait(void *ctx){((struct fixture*)ctx)->waits++;}
static const struct pr_power_ops ops={snapshot,apply,wait};
static const struct pr_power_proof proof={1,1,1,1,1};
static int alternate_snapshot(void *ctx,struct pr_snapshot *out){return snapshot(ctx,out);}
static enum pr_power_ack alternate_apply(void *ctx,enum pr_power_action a){return apply(ctx,a);}
static void alternate_wait(void *ctx){wait(ctx);}
static unsigned test_provider_binding(void)
{
    unsigned count=0;
    for(unsigned chip=1;chip<=2;chip++)
    for(unsigned which=0;which<7;which++){
        struct fixture f={.s={chip,PR_POWER_COLD}},other={.s={chip,PR_POWER_PREPARED}};
        struct pr_power_ops owner=ops,clone=ops;
        struct pr_power_session s={0};
        assert(pr_power_prepare(&owner,&f,&proof,4,&s)==PR_POWER_OK);
        unsigned reads=f.reads,calls=f.calls;
        const struct pr_power_ops *candidate=&owner;
        void *context=&f;
        switch(which){
        case 0: context=&other;break;
        case 1: candidate=&clone;break;
        case 2: owner.snapshot=alternate_snapshot;break;
        case 3: owner.apply=alternate_apply;break;
        case 4: owner.wait=alternate_wait;break;
        case 5: owner.snapshot=0;break;
        case 6: context=0;break;
        }
        assert(pr_power_release(candidate,context,4,&s)==PR_POWER_DENIED);
        assert(f.reads==reads&&f.calls==calls&&!other.reads&&!other.calls);
        assert(s.active&&!s.uncertain&&s.owner==&owner&&s.context==&f);
        owner=ops;
        assert(pr_power_release(&owner,&f,4,&s)==PR_POWER_RESTORED);
        assert(!s.owner&&!s.context&&!s.bound.snapshot&&!s.bound.apply&&!s.bound.wait);
        count++;
    }
    return count;
}
int main(void)
{
    unsigned states=0,proofs=0,roundtrips=0,faults=0;
    for(unsigned chip=0;chip<16;chip++)
    for(unsigned flags=0;flags<256;flags++){
        struct fixture f={.s={chip,flags}};
        struct pr_power_session s={0};
        int good=(chip==1||chip==2)&&flags==PR_POWER_COLD;
        assert(pr_power_is_cold(&f.s)==good);
        assert((pr_power_prepare(&ops,&f,&proof,4,&s)==PR_POWER_OK)==good);
        if(good){assert(f.calls==3);assert(pr_power_release(&ops,&f,4,&s)==PR_POWER_RESTORED);}
        else assert(!f.calls&&!s.active);
        states++;
    }
    for(unsigned i=0;i<32;i++){
        struct pr_power_proof p={i&1,(i>>1)&1,(i>>2)&1,(i>>3)&1,(i>>4)&1};
        struct fixture f={.s={1,PR_POWER_COLD}};
        struct pr_power_session s={0};
        assert((pr_power_prepare(&ops,&f,&p,4,&s)==PR_POWER_OK)==(i==31));
        if(i!=31)assert(!f.calls&&!f.reads);
        proofs++;
    }
    for(unsigned chip=1;chip<=2;chip++)
    for(unsigned delay=0;delay<=PR_POWER_MAX_POLLS;delay++){
        struct fixture f={.s={chip,PR_POWER_COLD},.delay=delay};
        struct pr_power_session s={0};
        assert(pr_power_prepare(&ops,&f,&proof,64,&s)==PR_POWER_OK);
        assert(s.active&&!s.uncertain&&f.s.flags==PR_POWER_PREPARED);
        assert(pr_power_release(&ops,&f,64,&s)==PR_POWER_RESTORED);
        assert(!s.active&&!s.uncertain&&f.s.flags==PR_POWER_COLD&&f.calls==6);
        for(unsigned j=0;j<6;j++)assert(f.history[j]==(enum pr_power_action)j);
        roundtrips++;
    }
    for(unsigned i=1;i<=3;i++){
        struct fixture f={.s={1,PR_POWER_COLD},.reject_at=i};
        struct pr_power_session s={0};
        assert(pr_power_prepare(&ops,&f,&proof,4,&s)==PR_POWER_RESTORED);
        assert(f.calls==2*i-1&&!s.active&&f.s.flags==PR_POWER_COLD);
        faults++;
        f=(struct fixture){.s={1,PR_POWER_COLD},.unknown_at=i};
        assert(pr_power_prepare(&ops,&f,&proof,4,&s)==PR_POWER_UNCERTAIN);
        assert(s.uncertain&&f.calls==i);
        assert(pr_power_release(&ops,&f,4,&s)==PR_POWER_DENIED&&f.calls==i);
        faults++;
    }
    for(unsigned i=4;i<=6;i++){
        for(unsigned unknown=0;unknown<=1;unknown++){
            struct fixture f={.s={1,PR_POWER_COLD},.reject_at=unknown?0:i,.unknown_at=unknown?i:0};
            struct pr_power_session s={0};
            assert(pr_power_prepare(&ops,&f,&proof,4,&s)==PR_POWER_OK);
            assert(pr_power_release(&ops,&f,4,&s)==PR_POWER_UNCERTAIN);
            assert(s.uncertain&&f.calls==i);
            faults++;
        }
    }
    for(unsigned i=1;i<=7;i++){
        for(unsigned change=0;change<=1;change++){
            struct fixture f={.s={1,PR_POWER_COLD},.fail_at=change?0:i,.change_at=change?i:0};
            struct pr_power_session s={0};
            assert(pr_power_prepare(&ops,&f,&proof,4,&s)==(i==1?PR_POWER_DENIED:PR_POWER_UNCERTAIN));
            assert(f.calls<=3);
            faults++;
        }
    }
    struct fixture f={.s={1,PR_POWER_COLD},.delay=5};
    struct pr_power_session s={0};
    assert(pr_power_prepare(&ops,&f,&proof,4,&s)==PR_POWER_UNCERTAIN);
    assert(s.uncertain&&f.calls==1&&f.waits==3);
    faults++;
    f=(struct fixture){.s={1,PR_POWER_COLD}};
    s=(struct pr_power_session){0};
    assert(pr_power_prepare(&ops,&f,&proof,0,&s)==PR_POWER_DENIED);
    assert(pr_power_prepare(&ops,&f,&proof,65,&s)==PR_POWER_DENIED);
    assert(!f.calls&&!f.reads);
    assert(!pr_power_is_cold(0));
    for(unsigned i=1;i<=7;i++){
        for(unsigned change=0;change<=1;change++){
            f=(struct fixture){.s={1,PR_POWER_COLD}};
            s=(struct pr_power_session){0};
            assert(pr_power_prepare(&ops,&f,&proof,4,&s)==PR_POWER_OK);
            if(change)f.change_at=f.reads+i;else f.fail_at=f.reads+i;
            assert(pr_power_release(&ops,&f,4,&s)==PR_POWER_UNCERTAIN);
            unsigned calls=f.calls;
            assert(pr_power_release(&ops,&f,4,&s)==PR_POWER_DENIED&&f.calls==calls);
            faults++;
        }
    }
    printf("Provider binding: %u adversarial substitutions PASS\n",test_provider_binding());
    printf("PCIe power: %u initial states, %u proof masks, %u round trips, %u fault cases PASS\n",states,proofs,roundtrips,faults);
}
