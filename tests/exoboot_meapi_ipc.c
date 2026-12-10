/* SPDX-License-Identifier: GPL-2.0-only */
#include "../exoboot/remote/meapi_ipc.h"
#include <assert.h>
#include <stdio.h>
struct fixture{uint32_t words[MI_WORDS];unsigned writes;};
static uint32_t load(void *p,unsigned i){assert(i<MI_WORDS);return ((struct fixture*)p)->words[i];}
static void store(void *p,unsigned i,uint32_t v){assert(i<MI_WORDS);struct fixture*f=p;f->words[i]=v;f->writes++;}
#define CHECK(x) do{assert(x);++n;}while(0)
int main(void){
 unsigned n=0;struct fixture f={0};struct meapi_ipc_bus b={&f,load,store};
 CHECK(!mi_init(&b,0));
 for(uint32_t g=1;g<=1000;g++){
   struct meapi_ipc_peer p={0},wrong={0};
   CHECK(mi_init(&b,g));CHECK(!mi_attach(&wrong,&b,g+1));CHECK(mi_attach(&p,&b,g));
   CHECK(mi_service(&b,g,2,8)==MI_WAIT);
   for(unsigned i=0;i<16;i++){
      uint32_t op=i%2?EXO_STATUS:EXO_PING,a=0,v=0;
      CHECK(mi_submit(&p,&b,op)==MI_OK);CHECK(mi_submit(&p,&b,op)==MI_BUSY);
      CHECK(mi_receive(&p,&b,&a,&v)==MI_WAIT);
      CHECK(mi_service(&b,g,2,8)==MI_OK);CHECK(mi_service(&b,g,2,8)==MI_WAIT);
      CHECK(mi_receive(&p,&b,&a,&v)==MI_OK);
      CHECK(a==(op==EXO_PING?1:2)&&v==(op==EXO_PING?3:8));
   }
   CHECK(!mi_attach(&wrong,&b,g));
   unsigned writes=f.writes;
   CHECK(mi_submit(&p,&b,EXO_REBOOT)==MI_INVALID);CHECK(f.writes==writes);
   uint32_t a,v;
   CHECK(mi_submit(&p,&b,EXO_STATUS)==MI_OK);
   f.words[MI_REQUEST+7]^=1;CHECK(mi_service(&b,g,2,8)==MI_INVALID);
   CHECK(mi_receive(&p,&b,&a,&v)==MI_LOST);
   f.words[MI_REQUEST+7]^=1;CHECK(mi_service(&b,g,2,8)==MI_LOST);
   CHECK(mi_init(&b,g+10000));CHECK(mi_receive(&p,&b,&a,&v)==MI_LOST);
   CHECK(mi_attach(&p,&b,g+10000));CHECK(mi_submit(&p,&b,EXO_STATUS)==MI_OK);
   CHECK(mi_service(&b,g+10000,2,8)==MI_OK);
   f.words[MI_RESPONSE+7]^=1;CHECK(mi_receive(&p,&b,&a,&v)==MI_LOST);
   f.words[MI_RESPONSE+7]^=1;CHECK(mi_receive(&p,&b,&a,&v)==MI_LOST);
   CHECK(mi_submit(&p,&b,EXO_STATUS)==MI_LOST);
 }
 printf("MEAPI IPC: %u checks PASS; shared layout=%u bytes\n",n,MI_WORDS*4u);
}
