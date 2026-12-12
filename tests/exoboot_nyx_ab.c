#include <assert.h>
#include <stdio.h>
#include "../exoboot/core/nyx_ab.h"
int main(void){
    uint8_t a[32]={1},b[32]={2},c[32]={3},zero[32]={0};
    struct ab_state initial={.magic=AB_MAGIC,.seq=1,.good=0,.trial=AB_NONE};
    memcpy(initial.digest[0],a,32);initial.checksum=ab_checksum(&initial);
    struct ab_state r=initial,n={0},h={0};
    assert(ab_valid(&r)&&!ab_valid(&n));
    assert(!ab_arm(&n,&r,zero));
    assert(ab_arm(&n,&r,b)&&n.good==0&&n.trial==1&&n.tries==2);
    assert(!ab_arm(&h,&n,c)&&!ab_confirm(&h,&n,&n));
    r=n;assert(ab_attempt(&h,&r)&&h.tries==1);
    assert(!ab_confirm(&n,&h,&r));
    assert(ab_confirm(&n,&h,&h)&&n.good==1&&n.trial==AB_NONE);
    assert(!memcmp(n.digest[0],a,32));
    r=n;assert(ab_arm(&n,&r,c)&&n.trial==0);
    r=n;assert(ab_attempt(&n,&r)&&n.tries==1);
    r=n;assert(ab_attempt(&n,&r)&&n.tries==0);
    assert(!ab_attempt(&h,&n));
    assert(ab_confirm(&h,&n,&n)&&h.good==0);
    assert(ab_rollback(&h,&n)&&h.good==1&&h.trial==AB_NONE);
    assert(!ab_hash_valid(h.digest[0])&&!memcmp(h.digest[1],b,32));
    assert(ab_latest(&n,&h)==1);
    /* Torn metadata: any changed byte must reject the newer record. */
    for(unsigned i=0;i<sizeof h;i++){
        struct ab_state bad=h;((uint8_t *)&bad)[i]^=1;
        assert(!ab_valid(&bad)&&ab_latest(&n,&bad)==0);
    }
    assert(ab_latest(&h,&h)==-2);
    r=h;r.seq=UINT32_MAX;r.checksum=ab_checksum(&r);
    assert(!ab_arm(&n,&r,c));
    for(unsigned left=0;left<8;left++){
        r=h;r.seq=UINT32_MAX-left;r.checksum=ab_checksum(&r);
        assert(!!ab_arm(&n,&r,c)==(left>=AB_TRIES+2));
        if(left>=AB_TRIES+2){
            struct ab_state t,u,v;
            assert(ab_attempt(&t,&n)&&ab_attempt(&u,&t)&&ab_rollback(&v,&u));
            assert(v.good==r.good&&v.trial==AB_NONE&&v.seq==r.seq+4);
            assert(ab_confirm(&v,&u,&u)&&v.good==u.trial);
        }
    }
    for(unsigned good=0;good<4;good++)
        for(unsigned trial=0;trial<4;trial++)
            for(unsigned tries=0;tries<4;tries++){
                r=initial;r.good=good;r.trial=trial;r.tries=tries;
                memcpy(r.digest[1],b,32);r.checksum=ab_checksum(&r);
                assert(ab_valid(&r)==(good<2&&trial<=2&&
                    (trial==2?tries==0:trial!=good&&tries<=2)));
            }
    puts("Nyx A/B: two-way update, confirmation, rollback, 88 torn records, 64 state combinations PASS");
    return 0;
}
