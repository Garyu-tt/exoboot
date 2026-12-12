#include <assert.h>
#include <stdio.h>
#include "../exoboot/core/nyx_ab_sd.h"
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
int main(void){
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
