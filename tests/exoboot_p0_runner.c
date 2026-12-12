/* SPDX-License-Identifier: GPL-2.0-only */
#include <stdio.h>
#include "../exoboot/core/p0_runner.h"
#define CHECK(x) do {if(!(x)){fprintf(stderr,"line %d\n",__LINE__);return 1;}}while(0)
struct mock { unsigned count,fail; int result; struct p0_runner *run; };
static int step(struct mock *m){return ++m->count!=m->fail;}
static int prep(void *p,const uint8_t *b,size_t n){(void)b;(void)n;return step(p);}
static int pub(void *p,size_t n){(void)n;return step(p);}
static int inv(void *p,void *machine){(void)machine;struct mock *m=p;return step(m)?m->result:-1;}
static int retire(void *p){return step(p);}
static int clear(void *p){return step(p);}
int main(void){
    const struct p0_run_ops ops={prep,pub,inv,retire,clear};
    const uint8_t code[4]={0};unsigned dummy=0,cases=0;
    for(unsigned fail=0;fail<=5;fail++)
      for(int result=-1;result<=2;result++){
        struct p0_runner r={0};struct mock m={0,fail,result,&r};
        enum p0_run_result got=p0_run_fixed(&r,&ops,&m,code,sizeof code,&dummy);
        unsigned stop=fail?fail:5;
        if(result<0||result>1){if(stop>3)stop=3;}
        CHECK(m.count==stop);
        CHECK(r.invoked==(stop>=3));
        if(fail||result<0||result>1){
            CHECK(got==P0_RUN_UNCERTAIN&&r.state==P0_RUN_QUARANTINED);
            CHECK(p0_run_fixed(&r,&ops,&m,code,sizeof code,&dummy)==P0_RUN_INVALID);
            CHECK(m.count==stop);
        }else{
            CHECK(got==(result?P0_RUN_OK:P0_RUN_REFUSED)&&r.state==P0_RUN_IDLE);
        }
        ++cases;
      }
    struct p0_runner r={0};struct mock m={0,0,1,&r};
    CHECK(p0_run_fixed(&r,&ops,&m,code,3,&dummy)==P0_RUN_INVALID);
    CHECK(!m.count&&r.state==P0_RUN_IDLE);
    r.state=P0_RUN_BUSY;
    CHECK(p0_run_fixed(&r,&ops,&m,code,4,&dummy)==P0_RUN_INVALID);
    CHECK(!m.count);
    r=(struct p0_runner){0};
    for(unsigned i=0;i<128;i++){
        m=(struct mock){0,0,(int)(i&1),&r};
        CHECK(p0_run_fixed(&r,&ops,&m,code,sizeof code,&dummy)==
            ((i&1)?P0_RUN_OK:P0_RUN_REFUSED));
        CHECK(r.state==P0_RUN_IDLE&&r.invoked&&m.count==5);
    }
    m=(struct mock){0,4,1,&r};
    CHECK(p0_run_fixed(&r,&ops,&m,code,sizeof code,&dummy)==P0_RUN_UNCERTAIN);
    CHECK(r.state==P0_RUN_QUARANTINED&&m.count==4);
    CHECK(p0_run_fixed(&r,&ops,&m,code,sizeof code,&dummy)==P0_RUN_INVALID&&m.count==4);
    puts("Persistent runner: 128 reuses and terminal retirement fault PASS");
    printf("P0 runner: %u lifecycle cases, invalid length and busy refusal PASS\n",cases);
}
