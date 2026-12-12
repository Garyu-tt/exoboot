#include <assert.h>
#include <stdio.h>
#include "meapi_uphy_b01.h"
struct sim { uint32_t regs[5],init[4]; unsigned count,writes,reads,waits,fail_write,stuck,blocked,block_after; };
static int ready(void *p){struct sim *s=p;return !s->blocked&&(!s->block_after||s->writes<s->block_after);}
static int rd(void *p,enum ub_reg r,uint32_t *v){struct sim *s=p;s->reads++;*v=s->regs[r];return 1;}
static int wr(void *p,enum ub_reg r,uint32_t v){
    struct sim *s=p;
    if(++s->writes==s->fail_write)return 0;
    if(r==UB_CTL10){assert(s->count<4);s->init[s->count++]=v;}
    if(r==UB_CTL1&&!(s->stuck==3))v=(v&~(1u<<15))|((v&8)?1u<<15:0);
    if(r==UB_CTL2){unsigned on=v&1; if((on&&s->stuck!=1)||(!on&&s->stuck==2))v|=2;else v&=~2u;}
    if(r==UB_CTL8){unsigned on=v&(1u<<12);if((on&&s->stuck!=4)||(!on&&s->stuck==5))v|=1u<<31;else v&=~(1u<<31);}
    s->regs[r]=v;return 1;
}
static int wait(void *p,unsigned us){struct sim *s=p;assert(us==10);s->waits++;return 1;}
int main(void){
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
