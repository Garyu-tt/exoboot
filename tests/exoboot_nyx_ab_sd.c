#include <assert.h>
#include <stdio.h>
#include "../exoboot/core/nyx_ab_sd.h"
#include "../exoboot/core/nyx_ab_watchdog.h"
struct file {unsigned present,size;uint8_t data[88];};
static struct file files[2];
static unsigned calls,fault,short_io,writes;
static int failed(void){return ++calls==fault;}
FRESULT f_open(FIL *f,const char *p,unsigned mode){
    if(failed())return FR_DISK_ERR;
    unsigned i=!strcmp(p,EXO_AB_META1);
    assert(i||!strcmp(p,EXO_AB_META0));
    *f=(FIL){i,mode,files[i].size};
    if(mode&FA_WRITE){files[i].present=1;files[i].size=0;f->size=0;writes++;}
    return files[i].present?FR_OK:FR_NO_FILE;
}
FRESULT f_read(FIL *f,void *p,UINT n,UINT *got){
    if(failed())return FR_DISK_ERR;
    *got=calls==short_io?n-1:n;memcpy(p,files[f->slot].data,*got);return FR_OK;
}
FRESULT f_write(FIL *f,const void *p,UINT n,UINT *got){
    if(failed())return FR_DISK_ERR;
    *got=calls==short_io?n-1:n;memcpy(files[f->slot].data,p,*got);files[f->slot].size=*got;return FR_OK;
}
FRESULT f_sync(FIL *f){(void)f;return failed()?FR_DISK_ERR:FR_OK;}
FRESULT f_close(FIL *f){(void)f;return failed()?FR_DISK_ERR:FR_OK;}
static void setup(struct ab_state *a,struct ab_state *b){
    memset(files,0,sizeof files);calls=fault=short_io=writes=0;
    for(unsigned i=0;i<2;i++){
        files[i].present=1;files[i].size=88;
        memcpy(files[i].data,i?b:a,88);
    }
}
static unsigned images[2],armed;
static void *read_slot(unsigned slot,const uint8_t *digest){
    assert(slot<2&&digest[0]==1+slot);
    return &images[slot];
}
static void release_slot(void *image){assert(image==&images[0]||image==&images[1]);}
static uint32_t ticks(void *ctx){(void)ctx;return 123;}
static int start_timer(void *ctx,unsigned ms){
    (void)ctx;assert(ms==60000&&writes==1);
    struct ab_state saved;
    memcpy(&saved,files[0].data,sizeof saved);
    assert(ab_valid(&saved)&&!saved.tries&&saved.trial<2);
    ++armed;
    return 1;
}
static int stop_timer(void *ctx){(void)ctx;return 1;}
static void check_single_attempt(void){
    const struct ab_boot_ops policy={ab_load,read_slot,release_slot,ab_commit_once};
    const struct ab_boot_ops legacy={ab_load,read_slot,release_slot,ab_commit};
    const struct ab_wd_ops timer={start_timer,stop_timer};
    for(unsigned good=0;good<2;++good){
        struct ab_state initial={.magic=AB_MAGIC,.seq=49,.good=good,.trial=AB_NONE};
        struct ab_state trial,h,r[2],next;
        initial.digest[good][0]=1+good;
        initial.checksum=ab_checksum(&initial);
        uint8_t digest[32]={0};digest[0]=2-good;
        assert(ab_arm(&trial,&initial,digest));
        /* Use the same FAT compare-and-commit and parser on the healthy path.
         * A stale observation must never confirm an old handoff. */
        setup(&initial,&trial);armed=0;
        struct ab_wd_guard healthy={0};
        struct wd_lease owner={0};
        unsigned running;
        assert(ab_wd_select_once(&policy,&h,&running,&healthy,&timer,NULL,
            ticks,AB_WD_PROOFS,&owner)==&images[1-good]);
        assert(armed==1&&running==1-good&&h.tries==0);
        assert(ab_wd_finish(&healthy,&timer,NULL,&h,0xa0u+running,1));
        assert(ab_load(r)==0&&ab_confirm_running(&next,&r[0],&h,0xa0u+running));
        assert(policy.commit(0,&r[0],&next)&&writes==2);
        assert(!policy.commit(0,&r[0],&next)&&writes==2);
        assert(ab_load(r)==1&&r[1].good==running&&r[1].trial==AB_NONE);
        assert(!memcmp(r[1].digest[good],initial.digest[good],32));
        assert(ab_boot_select(&legacy,&h,&running)==&images[1-good]);
        assert(writes==2&&!ab_valid(&h));
        for(unsigned point=0;point<=19;++point){
            setup(&initial,&trial);fault=point;armed=0;
            struct ab_wd_guard guard={0};
            struct wd_lease lease={0};
            unsigned slot;
            void *image=ab_wd_select_once(&policy,&h,&slot,&guard,&timer,NULL,
                ticks,AB_WD_PROOFS,&lease);
            if(point){
                assert(image!=&images[1-good]&&!armed&&writes<=1);
                assert(!memcmp(files[1].data,&trial,sizeof trial));
                fault=0;calls=0;
                int j=ab_load(r);
                assert(j>=0&&r[j].good==good);
                assert(!memcmp(&r[j],&trial,sizeof trial)||
                    (r[j].seq==51&&r[j].trial==1-good&&!r[j].tries));
            }else{
                assert(image==&images[1-good]&&armed==1&&h.tries==0&&h.seq==51);
                assert(slot==1-good&&writes==1);
                /* Model a cold IPL restart with no confirmation, using the
                 * ordinary selector and journal parser for recovery. */
                struct ab_state attempt=h;
                assert(ab_boot_select(&legacy,&h,&slot)==&images[good]&&slot==good);
                assert(ab_load(r)==1&&r[1].seq==52&&r[1].trial==AB_NONE);
                assert(!memcmp(r[1].digest[good],initial.digest[good],32));
                setup(&initial,&trial);
                assert(!ab_commit(1,&trial,&attempt)&&!writes);
                assert(ab_attempt(&next,&trial));
                assert(!policy.commit(1,&trial,&next)&&!writes);
                attempt.digest[good][1]^=1;
                attempt.checksum=ab_checksum(&attempt);
                assert(!policy.commit(1,&trial,&attempt)&&!writes);
            }
        }
    }
    puts("Desktop FAT model: one durable attempt, legacy recovery, 38 I/O faults PASS");
}
int main(void){
    check_single_attempt();
    struct ab_state good={.magic=AB_MAGIC,.seq=1,.good=0,.trial=AB_NONE},trial,next,r[2];
    uint8_t hash[32]={2};good.digest[0][0]=1;good.checksum=ab_checksum(&good);
    assert(ab_arm(&trial,&good,hash)&&ab_attempt(&next,&trial));
    setup(&good,&trial);
    assert(ab_commit(1,&trial,&next)&&calls==13&&writes==1);
    assert(ab_load(r)==0&&!memcmp(&r[0],&next,88));
    unsigned failures=0;
    for(unsigned i=1;i<=13;i++){
        setup(&good,&trial);fault=i;
        assert(!ab_commit(1,&trial,&next));
        assert(!memcmp(files[1].data,&trial,88));
        if(i<=6)assert(!writes);
        fault=0;calls=0;
        int j=ab_load(r);assert(j>=0);
        assert(!memcmp(&r[j],&trial,88)||!memcmp(&r[j],&next,88));
        failures++;
    }
    for(unsigned i=1;i<=6;i++){
        setup(&good,&trial);fault=i;
        assert(ab_load(r)==-3);
    }
    setup(&good,&trial);short_io=8;
    assert(!ab_commit(1,&trial,&next)&&files[0].size==87);
    short_io=0;assert(ab_load(r)==1);
    setup(&good,&trial);short_io=5;
    assert(!ab_commit(1,&trial,&next)&&!writes);
    setup(&good,&trial);files[1].data[0]^=1;
    assert(ab_load(r)==0);
    setup(&good,&trial);files[1].size=7;
    assert(ab_load(r)==0);
    setup(&good,&trial);assert(!ab_commit(0,&good,&trial)&&!writes);
    struct ab_state bad=next;bad.good=1;bad.trial=0;bad.digest[0][0]=9;bad.checksum=ab_checksum(&bad);
    assert(!ab_commit(1,&trial,&bad)&&!writes);
    setup(&trial,&trial);assert(ab_load(r)==-2);
    setup(&good,&trial);files[0].present=files[1].present=0;assert(ab_load(r)==-1);
    printf("A/B FAT journal: %u commit failures, 6 read failures, short IO, stale and illegal transitions PASS\n",failures);
    return 0;
}
