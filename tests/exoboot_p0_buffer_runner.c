/* SPDX-License-Identifier: GPL-2.0-only */
#include <stdio.h>
#include <string.h>
#include "../exoboot/core/p0_buffer_runner.h"
#define CHECK(x) do {if(!(x)){fprintf(stderr,"line %d\n",__LINE__);return 1;}}while(0)
static _Alignas(4096) uint8_t page[4096];
static const uint8_t code[4]={1,2,3,4};
struct mock {unsigned step,fail,invoked;enum p0_buffer_perm perm;};
static int step(struct mock *m){return ++m->step!=m->fail;}
static int has(void *opaque,uint8_t *p,size_t n,enum p0_buffer_perm perm){
    struct mock *m=opaque;
    return step(m)&&p==page&&n==sizeof page&&m->perm==perm;
}
static int sync_code(void *opaque,uint8_t *p,size_t n){
    struct mock *m=opaque;
    if(!step(m)||p!=page||n!=sizeof code||memcmp(p,code,n))return 0;
    for(size_t i=n;i<sizeof page;i++)if(p[i])return 0;
    return 1;
}
static int change(void *opaque,uint8_t *p,size_t n,enum p0_buffer_perm before,enum p0_buffer_perm after){
    struct mock *m=opaque;
    if(!step(m)||p!=page||n!=sizeof page||m->perm!=before||before==after)return 0;
    m->perm=after;return 1;
}
static int invoke(void *opaque,uint8_t *p,void *machine){
    struct mock *m=opaque;
    if(!step(m)||p!=page||m->perm!=P0_BUFFER_RX)return -1;
    ++m->invoked;return *(int *)machine;
}
int main(void){
    struct mock m={0};
    struct p0_buffer_call call={page,sizeof page,&m,{has,sync_code,change,invoke}};
    struct p0_runner r={0};
    int result=1;
    for(unsigned fail=0;fail<=8;fail++){
        m=(struct mock){.fail=fail};r=(struct p0_runner){0};memset(page,0xa5,sizeof page);
        enum p0_run_result got=p0_buffer_run(&r,&call,code,sizeof code,&result);
        if(fail){
            CHECK(got==P0_RUN_UNCERTAIN&&r.state==P0_RUN_QUARANTINED&&m.step==fail);
            CHECK(p0_buffer_run(&r,&call,code,sizeof code,&result)==P0_RUN_INVALID&&m.step==fail);
        }else{
            CHECK(got==P0_RUN_OK&&m.step==8&&m.invoked==1&&r.state==P0_RUN_IDLE);
            for(size_t i=0;i<sizeof page;i++)CHECK(!page[i]);
        }
    }
    m=(struct mock){0};r=(struct p0_runner){0};
    CHECK(p0_buffer_run(&r,&call,page+4,4,&result)==P0_RUN_INVALID&&!m.step);
    CHECK(p0_buffer_run(&r,&call,code,3,&result)==P0_RUN_INVALID&&!m.step);
    for(unsigned i=0;i<128;i++){
        m=(struct mock){0};result=i&1;
        CHECK(p0_buffer_run(&r,&call,code,4,&result)==(result?P0_RUN_OK:P0_RUN_REFUSED));
        CHECK(m.step==8&&m.invoked==1&&r.state==P0_RUN_IDLE);
    }
    puts("Buffer runner: 128 reuses, 8 terminal provider faults, 2 invalid inputs PASS");
    return 0;
}
