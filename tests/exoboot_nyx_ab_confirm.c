#include <assert.h>
#include <stdio.h>
#include "../exoboot/core/nyx_ab_confirm.h"
static struct ab_state r[2],receipt;
static unsigned mounts,unmounts,loads,commits,mount_fail,read_fail,commit_fail;
static int mount(void *ctx){(void)ctx;return ++mounts>mount_fail;}
static void unmount(void *ctx){(void)ctx;++unmounts;}
static int load(struct ab_state out[2]){
    if(++loads<=read_fail)return -3;
    memcpy(out,r,sizeof r);return ab_latest(&r[0],&r[1]);
}
static int commit(unsigned i,const struct ab_state *old,const struct ab_state *n){
    ++commits;assert(i==1&&!memcmp(old,&r[1],sizeof *old));
    r[0]=*n;return !commit_fail;
}
static const struct ab_confirm_ops ops={mount,unmount,load,commit};
static void setup(unsigned good){
    struct ab_state a={.magic=AB_MAGIC,.seq=1,.good=good,.trial=AB_NONE};
    a.digest[good][0]=1;a.checksum=ab_checksum(&a);
    uint8_t digest[32]={2};
    assert(ab_arm(&r[0],&a,digest)&&ab_attempt(&r[1],&r[0]));
    receipt=r[1];
    mounts=unmounts=loads=commits=mount_fail=read_fail=commit_fail=0;
}
static enum ab_confirm_result tick(struct ab_confirm_job *j,uint32_t now){
    return ab_confirm_tick(j,&ops,0,0xa0+receipt.trial,now);
}
int main(void){
    unsigned cases=0;
    setup(0);
    assert(ab_auto_confirm_allowed(&receipt,0xa1,1));
    assert(!ab_auto_confirm_allowed(&receipt,0xa1,0));
    assert(!ab_auto_confirm_allowed(&receipt,0xa1,2));
    assert(!ab_auto_confirm_allowed(&receipt,0xa0,1));
    assert(!ab_auto_confirm_allowed(NULL,0xa1,1));
    struct ab_state armed=receipt;
    armed.tries=AB_TRIES;armed.checksum=ab_checksum(&armed);
    assert(!ab_auto_confirm_allowed(&armed,0xa1,1));
    struct ab_state stable=receipt;
    stable.good=stable.trial;stable.trial=AB_NONE;stable.tries=0;
    stable.checksum=ab_checksum(&stable);
    assert(!ab_auto_confirm_allowed(&stable,0xa1,1));
    for(unsigned good=0;good<2;good++)
      for(unsigned m=0;m<=3;m++)
        for(unsigned l=0;l<=3;l++){
            setup(good);mount_fail=m;read_fail=l;
            struct ab_confirm_job j={0};
            uint32_t t=UINT32_MAX-100;
            assert(ab_confirm_begin(&j,&receipt,0xa0+receipt.trial,t));
            for(unsigned n=0;n<3;n++){
                tick(&j,t+250*n);
                unsigned count=mounts;
                tick(&j,t+250*n+249);assert(mounts==count);
            }
            assert(j.result==(m+l<3?AB_CONFIRM_OK:AB_CONFIRM_READ_FAILED));
            assert(commits==(m+l<3)&&mounts<=3&&unmounts==loads);
            unsigned count=mounts;tick(&j,t+2000);assert(mounts==count);
            ++cases;
        }
    setup(0);struct ab_confirm_job j={0};commit_fail=1;
    assert(ab_confirm_begin(&j,&receipt,0xa1,0));
    assert(tick(&j,0)==AB_CONFIRM_UNCERTAIN&&commits==1);
    assert(tick(&j,1000)==AB_CONFIRM_UNCERTAIN&&commits==1);
    setup(0);j=(struct ab_confirm_job){0};
    assert(ab_confirm_begin(&j,&receipt,0xa1,0));
    assert(ab_confirm_tick(&j,&ops,0,0xa0,0)==AB_CONFIRM_REJECTED&&!mounts);
    setup(0);j=(struct ab_confirm_job){0};
    assert(ab_confirm_begin(&j,&receipt,0xa1,0));
    r[0]=r[1];assert(tick(&j,0)==AB_CONFIRM_REJECTED&&!commits);
    printf("A/B confirmation: fail-closed hold, %u mount/read fault combinations, wraparound, stale marker, uncertain commit PASS\n",cases);
}
