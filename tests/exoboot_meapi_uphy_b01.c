#include <assert.h>
#include <stdio.h>
#include "meapi_uphy_b01.h"
struct sim { uint32_t regs[6],init[4]; unsigned count,writes,reads,waits,fail_write,stuck,blocked,block_after,ignore_write,fail_wait; };
static int ready(void *p){struct sim *s=p;return !s->blocked&&(!s->block_after||s->writes<s->block_after);}
static int rd(void *p,enum ub_reg r,uint32_t *v){struct sim *s=p;s->reads++;*v=s->regs[r];return 1;}
static int wr(void *p,enum ub_reg r,uint32_t v){
    struct sim *s=p;
    if(++s->writes==s->fail_write)return 0;
    if(s->writes==s->ignore_write)return 1;
    if(r==UB_CTL10){assert(s->count<4);s->init[s->count++]=v;}
    if(r==UB_CTL1&&!(s->stuck==3))v=(v&~(1u<<15))|((v&8)?1u<<15:0);
    if(r==UB_CTL2){unsigned on=v&1; if((on&&s->stuck!=1)||(!on&&s->stuck==2))v|=2;else v&=~2u;}
    if(r==UB_CTL8){unsigned on=v&(1u<<12);if((on&&s->stuck!=4)||(!on&&s->stuck==5))v|=1u<<31;else v&=~(1u<<31);}
    s->regs[r]=v;return 1;
}
static int wait(void *p,unsigned us){struct sim *s=p;assert(us==10||us==1);s->waits++;return s->waits!=s->fail_wait;}

#define REF_MUX ((1u<<14)|(3u<<16)|(3u<<18)|(1u<<20)|(1u<<22))
struct lane_sim {uint32_t mux,ctl1[6],words[6][11];unsigned counts[6],writes,fail,change,blocked;};
static int lr(void *p){return !((struct lane_sim *)p)->blocked;}
static int lm(void *p,uint32_t *v){struct lane_sim *s=p;*v=s->mux;if(s->change&&s->writes>=s->change)*v^=1u<<12;return 1;}
static int lread(void *p,unsigned lane,enum ub_lane_reg r,uint32_t *v){
    struct lane_sim *s=p;assert(lane<6&&r==UB_LANE_CTL1);*v=s->ctl1[lane];return 1;
}
static int lwrite(void *p,unsigned lane,enum ub_lane_reg r,uint32_t v){
    struct lane_sim *s=p;assert(lane<6);
    if(++s->writes==s->fail)return 0;
    if(r==UB_LANE_CTL1)s->ctl1[lane]=v;
    else{assert(r==UB_LANE_CTL8&&s->counts[lane]<11);s->words[lane][s->counts[lane]++]=v;}
    return 1;
}
static void test_lanes(void){
    const struct ub_lane_ops o={lr,lm,lread,lwrite};
    const uint32_t usb[]={0x09010002u,0x09040032u,0x09070022u,0x09352587u,0x09490fc7u,
        0x09520001u,0x09533c0fu,0x0956c00fu,0x095dff07u,0x095e141au,0x09970080u};
    for(unsigned mux=0;mux<4096;mux++){
        struct lane_sim s={.mux=mux<<12};struct ub_session u={0};
        for(unsigned i=0;i<6;i++)s.ctl1[i]=0x12345678u;
        enum ub_result r=ub_prepare_lanes(&u,&o,&s);
        if(s.mux!=REF_MUX){assert(r==UB_BLOCKED&&!s.writes&&!u.attempted);continue;}
        assert(r==UB_OK&&u.complete&&s.writes==39);
        for(unsigned i=0;i<6;i++){
            unsigned is_usb=!!(0x32u&(1u<<i));
            assert(s.counts[i]==(is_usb?11u:1u));
            for(unsigned j=0;j<s.counts[i];j++)assert(s.words[i][j]==(is_usb?usb[j]:0x09970080u));
            assert(s.ctl1[i]==(is_usb?0x12345678u:0x11345678u));
        }
        assert(ub_prepare_lanes(&u,&o,&s)==UB_INVALID&&s.writes==39);
    }
    for(unsigned i=1;i<=39;i++){
        struct lane_sim s={.mux=REF_MUX,.fail=i};struct ub_session u={0};
        assert(ub_prepare_lanes(&u,&o,&s)==UB_IO&&s.writes==i&&!u.complete);
        assert(ub_prepare_lanes(&u,&o,&s)==UB_INVALID);
        s=(struct lane_sim){.mux=REF_MUX,.change=i};u=(struct ub_session){0};
        assert(ub_prepare_lanes(&u,&o,&s)==UB_BLOCKED&&s.writes==i&&!u.complete);
    }
    struct lane_sim s={.mux=REF_MUX,.blocked=1};struct ub_session u={0};
    assert(ub_prepare_lanes(&u,&o,&s)==UB_BLOCKED&&!s.writes);
    puts("B01 lanes: 4096 mux patterns, 39 write faults, 39 mux changes, ownership denial and replay PASS");
}

static void test_handoff(void){
    const struct ub_ops o={ready,rd,wr,wait};
    struct sim s={0};struct ub_session u={0};
    assert(ub_handoff(&u,&o,&s)==UB_INVALID&&!s.writes);
    u=(struct ub_session){.attempted=1,.complete=1,.stage=UB_STAGE_LANES};
    assert(ub_handoff(&u,&o,&s)==UB_INVALID&&!s.writes);
    u=(struct ub_session){0};
    assert(ub_calibrate(&u,&o,&s)==UB_OK);
    s.regs[UB_CAR_CFG0]=0x80000005u;
    struct sim base=s;struct ub_session cal=u;
    assert(ub_handoff(&u,&o,&s)==UB_OK&&u.handoff_complete);
    assert(s.writes==base.writes+5&&s.regs[UB_CAR_CFG0]==0x81002040u);
    assert((s.regs[UB_CTL1]&0x8018u)==0x8008u);
    assert(!(s.regs[UB_CTL2]&7u)&&!(s.regs[UB_CTL8]&0x8000b000u));
    assert(ub_handoff(&u,&o,&s)==UB_INVALID);
    for(unsigned i=1;i<=5;i++){
        s=base;u=cal;s.fail_write=base.writes+i;
        assert(ub_handoff(&u,&o,&s)==UB_IO&&!u.handoff_complete);
        assert(s.writes==base.writes+i&&ub_handoff(&u,&o,&s)==UB_INVALID);
        s=base;u=cal;s.ignore_write=base.writes+i;
        assert(ub_handoff(&u,&o,&s)==UB_BLOCKED&&!u.handoff_complete);
        assert(ub_handoff(&u,&o,&s)==UB_INVALID);
    }
    for(unsigned i=1;i<=3;i++){
        s=base;u=cal;s.fail_wait=base.waits+i;
        assert(ub_handoff(&u,&o,&s)==UB_IO&&!u.handoff_complete);
    }
    s=base;u=cal;s.regs[UB_CTL1]&=~(1u<<15);
    assert(ub_handoff(&u,&o,&s)==UB_BLOCKED&&s.writes==base.writes);
    s=base;u=cal;s.regs[UB_CAR_CFG0]|=1u<<24;
    assert(ub_handoff(&u,&o,&s)==UB_BLOCKED&&s.writes==base.writes);
    s=base;u=cal;s.block_after=base.writes+1;
    assert(ub_handoff(&u,&o,&s)==UB_BLOCKED&&s.writes==base.writes+1);
    puts("B01 CAR: 5 write failures, 5 ignored writes, 3 fence failures, 5 admission/ownership cases, success and replay PASS");
}

struct combined {struct sim pll;struct lane_sim lanes;unsigned writes,fail;};
static int cr(void *p){struct combined *c=p;return ready(&c->pll)&&lr(&c->lanes);}
static int cm(void *p,uint32_t *v){return lm(&((struct combined *)p)->lanes,v);}
static int cpr(void *p,enum ub_reg r,uint32_t *v){return rd(&((struct combined *)p)->pll,r,v);}
static int cpw(void *p,enum ub_reg r,uint32_t v){
    struct combined *c=p;
    if(++c->writes==c->fail)return 0;
    assert(c->lanes.writes==39);return wr(&c->pll,r,v);
}
static int clr(void *p,unsigned lane,enum ub_lane_reg r,uint32_t *v){return lread(&((struct combined *)p)->lanes,lane,r,v);}
static int clw(void *p,unsigned lane,enum ub_lane_reg r,uint32_t v){
    struct combined *c=p;
    if(++c->writes==c->fail)return 0;
    assert(!c->pll.writes);return lwrite(&c->lanes,lane,r,v);
}
static int cw(void *p,unsigned us){return wait(&((struct combined *)p)->pll,us);}
static void test_combined(void){
    const struct ub_ops p={cr,cpr,cpw,cw};
    const struct ub_lane_ops l={cr,cm,clr,clw};
    struct combined c={.lanes={.mux=REF_MUX}};
    struct ub_transaction t={0};
    assert(ub_initialize(&t,&l,&p,&c)==UB_OK&&t.phase==UB_PHASE_DONE&&c.writes==62);
    assert(ub_initialize(&t,&l,&p,&c)==UB_INVALID&&c.writes==62);
    for(unsigned i=1;i<=62;i++){
        c=(struct combined){.lanes={.mux=REF_MUX},.fail=i};t=(struct ub_transaction){0};
        assert(ub_initialize(&t,&l,&p,&c)==UB_IO&&t.result==UB_IO&&c.writes==i);
        assert(t.phase==(i<=39?UB_PHASE_LANES:i<=57?UB_PHASE_PLL:UB_PHASE_CAR));
        assert(ub_initialize(&t,&l,&p,&c)==UB_INVALID&&c.writes==i);
    }
    c=(struct combined){.lanes={.mux=REF_MUX}};t=(struct ub_transaction){0};c.pll.regs[UB_CTL1]=8;
    assert(ub_initialize(&t,&l,&p,&c)==UB_BLOCKED&&!c.writes&&t.phase==UB_PHASE_PREFLIGHT);
    c=(struct combined){.lanes={.mux=REF_MUX}};t=(struct ub_transaction){0};c.pll.regs[UB_CAR_CFG0]=1u<<24;
    assert(ub_initialize(&t,&l,&p,&c)==UB_BLOCKED&&!c.writes);
    puts("UPHY transaction: 62 write failures, 2 preflight blocks, success and replay PASS");
}
int main(void){
    test_combined();
    test_handoff();
    test_lanes();
    const struct ub_ops o={ready,rd,wr,wait};
    struct sim s={0};struct ub_session session={0};
    assert(ub_calibrate(&session,&o,&s)==UB_OK);
    assert(session.complete&&session.attempted&&s.count==4);
    assert(s.init[0]==0x09020000u&&s.init[1]==0x09037051u&&s.init[2]==0x09250130u&&s.init[3]==0x091e0017u);
    assert(s.regs[UB_CTL1]&(1u<<15));assert(s.regs[UB_CTL1]&16);
    assert(s.regs[UB_CTL2]&4);assert(s.regs[UB_CTL8]&(1u<<15));
    unsigned count=s.writes;
    assert(ub_calibrate(&session,&o,&s)==UB_INVALID&&s.writes==count);
    for(unsigned i=1;i<=count;i++){
        s=(struct sim){.fail_write=i};session=(struct ub_session){0};
        assert(ub_calibrate(&session,&o,&s)==UB_IO&&s.writes==i&&!session.complete);
        assert(ub_calibrate(&session,&o,&s)==UB_INVALID);
    }
    for(unsigned i=1;i<=5;i++){
        s=(struct sim){.stuck=i};session=(struct ub_session){0};
        assert(ub_calibrate(&session,&o,&s)==UB_TIMEOUT&&!session.complete);
        assert(s.waits>=10000&&s.waits<=10002);
    }
    s=(struct sim){.blocked=1};session=(struct ub_session){0};
    assert(ub_calibrate(&session,&o,&s)==UB_BLOCKED&&!s.writes&&!s.reads);
    s=(struct sim){.block_after=4};session=(struct ub_session){0};
    assert(ub_calibrate(&session,&o,&s)==UB_BLOCKED&&s.writes==4&&!session.complete);
    s=(struct sim){0};s.regs[UB_CTL1]=8;session=(struct ub_session){0};
    assert(ub_calibrate(&session,&o,&s)==UB_BLOCKED&&!s.writes);
    printf("UPHY B01: %u write faults, 5 poll faults, 3 admission faults, success and replay PASS\n",count);
    return 0;
}
