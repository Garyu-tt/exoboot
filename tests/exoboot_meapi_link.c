/* SPDX-License-Identifier: GPL-2.0-only */
#include "../exoboot/remote/meapi_link.h"
#include <assert.h>
#include <stdio.h>
#define MEAPI_DENIED_TEST_OPCODE UINT32_MAX
/* Keep the negative probe outside the broadest production admin allowlist.
 * Deriving it from the last feature opcode is unsafe when a new opcode is
 * allocated immediately afterwards. */
_Static_assert(!((MEAPI_DENIED_TEST_OPCODE>=MA_CHALLENGE&&
                  MEAPI_DENIED_TEST_OPCODE<=MA_LINUX_DIRECT14_READ)||
                 MEAPI_DENIED_TEST_OPCODE==MA_TELEMETRY_SNAPSHOT||
                 MEAPI_DENIED_TEST_OPCODE==MA_TELEMETRY_HISTORY||
                 MEAPI_DENIED_TEST_OPCODE==MA_INTERFACE||
                 MEAPI_DENIED_TEST_OPCODE==MA_LD16_RESERVATIONS||
                 MEAPI_DENIED_TEST_OPCODE==MA_LD16_SD_TEST||
                 MEAPI_DENIED_TEST_OPCODE==MA_LD16_SD_STATUS),
               "negative test opcode overlaps the admin allowlist");
_Static_assert(MA_LD16_SD_TEST==0x227&&MA_LD16_SD_STATUS==0x228,"LD16 SD opcode ABI");
#if defined(EXO_LD16_INVENTORY) && defined(EXO_AB_TRIAL_HOLD) && defined(EXO_LD16_SD_TRIAL)
#define TEST_SD_ROUTE 1
#else
#define TEST_SD_ROUTE 0
#endif
struct fixture {
    struct meapi_link link;
    uint8_t rx[MEAPI_MUX_FRAME],tx[MEAPI_MUX_FRAME],request[MEAPI_MUX_FRAME];
    uint8_t *dst;
    const uint8_t *src;
    unsigned calls, r_pending,t_pending,have,hold_tx,short_rx,stop_wait,stops,replies;
    uint32_t responses[64][3];
};
static struct fixture f;
static int en(void *v){struct fixture*m=v;++m->calls;return EXOP_OK;}
static int rx(void*v,uint8_t*b,size_t n){struct fixture*m=v;++m->calls;assert(!m->r_pending&&n==sizeof m->rx);m->r_pending=1;m->dst=b;return EXOP_OK;}
static int rp(void*v,size_t*n){struct fixture*m=v;++m->calls;assert(m->r_pending);if(!m->have)return EXOP_WAIT;memcpy(m->dst,m->request,sizeof m->request);m->have=m->r_pending=0;*n=m->short_rx?1:sizeof m->request;return EXOP_OK;}
static int tx(void*v,const uint8_t*b,size_t n){struct fixture*m=v;++m->calls;assert(!m->t_pending&&n==sizeof m->tx);m->src=b;m->t_pending=1;return EXOP_OK;}
static int tp(void*v,size_t*n){struct fixture*m=v;++m->calls;assert(m->t_pending);if(m->hold_tx)return EXOP_WAIT;const uint8_t*p=m->src;size_t end=24+exo_cmd_get(p+16);assert(end>=36&&end<=MEAPI_MUX_FRAME);assert(exo_cmd_get(p)==MEAPI_REPLY&&exo_cmd_get(p+20)==meapi_mux_crc(p,end)&&meapi_link_padding(p,end));assert(m->replies<64);unsigned i=m->replies++;m->responses[i][0]=exo_cmd_get(p+4);m->responses[i][1]=exo_cmd_get(p+12);m->responses[i][2]=exo_cmd_get(p+24);m->t_pending=0;*n=sizeof m->tx;return EXOP_OK;}
static int stop(void*v){struct fixture*m=v;++m->calls;++m->stops;if(m->stop_wait)return EXOP_WAIT;m->r_pending=m->t_pending=0;return EXOP_OK;}
static void status(void*v,uint32_t*a,uint32_t*b){(void)v;*a=2;*b=1;}
static const struct exo_passive_io io={en,rx,rp,tx,tp,stop,status};
static void step(void){unsigned n=f.calls;meapi_link_step(&f.link,&io,&f);assert(f.calls-n<=1);}
static void steps(unsigned n){while(n--)step();}
static void hello(uint32_t gen){assert(!f.have);memset(f.request,0,sizeof f.request);exo_cmd_put(f.request,MEAPI_HELLO);exo_cmd_put(f.request+8,gen);exo_cmd_put(f.request+20,meapi_mux_crc(f.request,24));f.have=1;}
static void request(unsigned ch,unsigned seq,uint32_t gen,unsigned op){uint8_t v[4];exo_cmd_put(v,op);assert(!f.have);memset(f.request,0,sizeof f.request);assert(meapi_mux_encode(f.request,sizeof f.request,gen,ch,seq,v,4)==28);f.have=1;}
static void body_request(unsigned ch,unsigned seq,uint32_t gen,const uint8_t *body,size_t n){
    assert(!f.have);memset(f.request,0,sizeof f.request);
    assert(meapi_mux_encode(f.request,sizeof f.request,gen,ch,seq,body,n)==24+n);f.have=1;
}
static void admit(void){for(unsigned i=0;i<30;i++){step();if(!f.have&&f.link.in!=ML_READY)return;}assert(!"admission stalled");}
static uint8_t image[MS_SIZE];
static void read_request(unsigned seq,unsigned offset){
    uint8_t v[8];exo_cmd_put(v,MS_READ);exo_cmd_put(v+4,offset);
    assert(!f.have);memset(f.request,0,sizeof f.request);
    assert(meapi_mux_encode(f.request,sizeof f.request,5000,0,seq,v,8)==32);f.have=1;
}
static void window_test(void){
    memset(&f,0,sizeof f);
    assert(meapi_link_start(&f.link,f.rx,f.tx));hello(5000);steps(24);
    assert(ms_offer(&f.link.screen,image,MS_SIZE,5000));
    for(unsigned w=0;w<12;w++){
        f.hold_tx=1;
        for(unsigned i=0;i<4;i++){
            unsigned k=w*4+i;read_request(k+1,k*MS_CHUNK);admit();
        }
        f.hold_tx=0;steps(100);
        assert(f.replies==1+(w+1)*4);
        for(unsigned i=0;i<4;i++){
            unsigned k=w*4+i;
            assert(f.responses[k+1][1]==k+1&&f.responses[k+1][2]==ML_OK);
        }
        assert(f.link.screen.offset==(w+1)*4*MS_CHUNK);
    }
    puts("MEAPI screenshot window: 48 ordered reads, 12 windows PASS");
}
static unsigned pad_calls;
static size_t admin_test(uint32_t gen,const struct meapi_packet *p,uint8_t *out,
        uint32_t *st,uint32_t *a,uint32_t *b){
    (void)gen;(void)out;
    uint32_t op=exo_cmd_get(p->payload);
    assert(op==MA_GAMEPAD||op==MA_PCIE_EVIDENCE||op==MA_UPDATE_PREFLIGHT||op==MA_PCIE_SUPPLIES||op==MA_UPHY_CLOCK||op==MA_PCIE_FPS||op==MA_AB_STATUS||op==MA_WATCHDOG_STATUS
#ifdef EXO_LD16_INVENTORY
        ||op==MA_LD16_RESERVATIONS
#endif
        ||(TEST_SD_ROUTE&&(op==MA_LD16_SD_TEST||op==MA_LD16_SD_STATUS))
#ifdef EXO_R228_PROFILE14_LAB
        ||op==MA_LD14_ASSET_STATUS||op==MA_LD14_ASSET_BEGIN||
          op==MA_LD14_ASSET_DATA||op==MA_LD14_ASSET_FINISH||
          op==MA_LD14_ASSET_ABORT
#elif defined(EXO_R228_PROFILE7_LAB)
        ||op==MA_R228_START||op==MA_R228_STATUS||op==MA_R228_READ
#endif
#ifdef EXO_R228_PROFILE14_LAB
        ||op==MA_LINUX_DIRECT14_START||op==MA_LINUX_DIRECT14_STATUS||
          op==MA_LINUX_DIRECT14_READ
#endif
    );
    ++pad_calls;*st=ML_OK;*a=*b=0;
    if(op==MA_PCIE_EVIDENCE){
        *a=MA_PCIE_EVIDENCE_VERSION;*b=MA_PCIE_EVIDENCE_WORDS*4;
        for(unsigned i=0;i<MA_PCIE_EVIDENCE_WORDS;i++)exo_cmd_put(out+i*4,i);
        return *b;
    }
    return 0;
}
/* This fixture substitutes admin_test at the routing boundary. Body checks
 * belong to the authenticated handler, not to the link dispatcher. */
static void sd_route_test(void){
    memset(&f,0,sizeof f);
    assert(meapi_link_start(&f.link,f.rx,f.tx));hello(6000);steps(24);
    f.link.admin=admin_test;
    const unsigned initial=pad_calls;
    const uint32_t op[]={MA_LD16_SD_TEST,MA_LD16_SD_STATUS,MA_LD16_SD_ACTION,0x229};
    for(unsigned i=0;i<sizeof op/sizeof *op;i++){
        for(unsigned ch=0;ch<2;ch++){
            unsigned dispatch=TEST_SD_ROUTE&&ch==0&&i<2;
            unsigned before=pad_calls,replies=f.replies;
            request(ch,i+1,6000,op[i]);steps(24);
            assert(pad_calls==before+dispatch&&f.replies==replies+1);
            assert(f.responses[replies][0]==ch&&f.responses[replies][1]==i+1);
            assert(f.responses[replies][2]==(dispatch?ML_OK:ML_DENIED));
        }
    }
    assert(pad_calls==initial+2*TEST_SD_ROUTE);
}
static unsigned extension_calls;
static uint8_t extension_body[MEAPI_MUX_PAYLOAD];
static size_t extension_length;
static size_t extension_admin(uint32_t gen,const struct meapi_packet *p,uint8_t *out,
        uint32_t *st,uint32_t *a,uint32_t *b){
    (void)out;
    assert(gen==6000&&p->channel==MEAPI_MANAGEMENT&&p->length>=4);
    uint32_t op=exo_cmd_get(p->payload);
    assert(op==MA_INTERFACE||op==MA_TELEMETRY_SNAPSHOT||op==MA_TELEMETRY_HISTORY);
    ++extension_calls;extension_length=p->length;
    memcpy(extension_body,p->payload,p->length);
    /* Routing only: this fixture grants no authentication or mutation.
     * The real callback must still verify its nonce/HMAC and wire schema. */
    *st=ML_DENIED;*a=0x1234;*b=gen;return 0;
}
static void extension_routing_test(void){
    memset(&f,0,sizeof f);extension_calls=0;extension_length=0;
    assert(meapi_link_start(&f.link,f.rx,f.tx));hello(6000);steps(24);
    f.link.admin=extension_admin;
    uint8_t body[44];
    memset(body,0x91,sizeof body);
    exo_cmd_put(body,MA_INTERFACE);exo_cmd_put(body+4,1);exo_cmd_put(body+8,1);
    body_request(0,1,6000,body,sizeof body);steps(24);
    assert(extension_calls==1&&extension_length==sizeof body&&!memcmp(extension_body,body,sizeof body));
    assert(f.responses[f.replies-1][2]==ML_DENIED&&exo_cmd_get(f.tx+28)==0x1234&&exo_cmd_get(f.tx+32)==6000);
    request(0,2,6000,MA_INTERFACE);steps(24);
    assert(extension_calls==2&&extension_length==4&&f.responses[f.replies-1][2]==ML_DENIED);
    request(0,3,6000,MA_TELEMETRY_SNAPSHOT);steps(24);
    request(0,4,6000,MA_TELEMETRY_HISTORY);steps(24);
    assert(extension_calls==4&&f.responses[f.replies-1][2]==ML_DENIED);
    for(unsigned lane=1;lane<MEAPI_CHANNELS;++lane){
        request(lane,1,6000,MA_INTERFACE);steps(24);
        assert(extension_calls==4&&f.responses[f.replies-1][2]==ML_DENIED);
    }
    request(0,5,6000,MEAPI_DENIED_TEST_OPCODE);steps(24);
    assert(extension_calls==4&&f.responses[f.replies-1][2]==ML_DENIED);
    body_request(0,6,6000,body,3);steps(24);
    assert(extension_calls==4&&f.responses[f.replies-1][2]==ML_BAD_REQUEST);
    f.link.admin=NULL;
    request(0,7,6000,MA_INTERFACE);steps(24);
    assert(extension_calls==4&&f.responses[f.replies-1][2]==ML_DENIED);
    puts("MEAPI extension routing: management-only admin dispatch; no authentication grant PASS");
}
int main(void){
    window_test();
    extension_routing_test();
    memset(&f,0,sizeof f);
    assert(meapi_link_start(&f.link,f.rx,f.tx));hello(4000);steps(24);
    f.link.admin=admin_test;
    request(0,1,4000,MA_GAMEPAD);steps(24);
    assert(pad_calls==1&&f.responses[f.replies-1][2]==ML_OK);
    request(0,2,4000,MA_PCIE_EVIDENCE);steps(24);
    assert(pad_calls==2&&f.responses[f.replies-1][2]==ML_OK);
    assert(exo_cmd_get(f.tx+16)==44&&exo_cmd_get(f.tx+28)==1&&exo_cmd_get(f.tx+32)==32);
    for(unsigned i=0;i<8;i++)assert(exo_cmd_get(f.tx+36+4*i)==i);
    request(0,3,4000,MA_UPDATE_PREFLIGHT);steps(24);
    assert(pad_calls==3&&f.responses[f.replies-1][2]==ML_OK);
    request(0,4,4000,MA_PCIE_SUPPLIES);steps(24);
    assert(pad_calls==4&&f.responses[f.replies-1][2]==ML_OK);
    request(0,5,4000,MA_UPHY_CLOCK);steps(24);
    assert(pad_calls==5&&f.responses[f.replies-1][2]==ML_OK);
    request(0,6,4000,MA_PCIE_FPS);steps(24);
    assert(pad_calls==6&&f.responses[f.replies-1][2]==ML_OK);
    request(0,7,4000,MA_AB_STATUS);steps(24);
    assert(pad_calls==7&&f.responses[f.replies-1][2]==ML_OK);
    request(0,8,4000,MA_WATCHDOG_STATUS);steps(24);
    assert(pad_calls==8&&f.responses[f.replies-1][2]==ML_OK);
#ifdef EXO_R228_PROFILE14_LAB
    request(0,9,4000,MA_LD14_ASSET_STATUS);steps(24);
    request(0,10,4000,MA_LD14_ASSET_BEGIN);steps(24);
    request(0,11,4000,MA_LD14_ASSET_DATA);steps(24);
    request(0,12,4000,MA_LD14_ASSET_FINISH);steps(24);
    request(0,13,4000,MA_LD14_ASSET_ABORT);steps(24);
    assert(pad_calls==13&&f.responses[f.replies-1][2]==ML_OK);
    request(0,14,4000,MA_LINUX_DIRECT14_START);steps(24);
    request(0,15,4000,MA_LINUX_DIRECT14_STATUS);steps(24);
    request(0,16,4000,MA_LINUX_DIRECT14_READ);steps(24);
    assert(pad_calls==16&&f.responses[f.replies-1][2]==ML_OK);
    request(0,17,4000,MEAPI_DENIED_TEST_OPCODE);steps(24);
    assert(pad_calls==16&&f.responses[f.replies-1][2]==ML_DENIED);
#elif defined(EXO_R228_PROFILE7_LAB)
    request(0,9,4000,MA_R228_START);steps(24);
    request(0,10,4000,MA_R228_STATUS);steps(24);
    request(0,11,4000,MA_R228_READ);steps(24);
    assert(pad_calls==11&&f.responses[f.replies-1][2]==ML_OK);
    request(0,12,4000,MEAPI_DENIED_TEST_OPCODE);steps(24);
    assert(pad_calls==11&&f.responses[f.replies-1][2]==ML_DENIED);
#else
    request(0,9,4000,MEAPI_DENIED_TEST_OPCODE);steps(24);
    assert(pad_calls==8&&f.responses[f.replies-1][2]==ML_DENIED);
    request(0,10,4000,MA_LD16_RESERVATIONS);steps(24);
#ifdef EXO_LD16_INVENTORY
    assert(pad_calls==9&&f.responses[f.replies-1][2]==ML_OK);
#else
    assert(pad_calls==8&&f.responses[f.replies-1][2]==ML_DENIED);
#endif
    /* Adjacent LD16 job numbers must still be denied. */
    request(0,11,4000,0x225);steps(24);
    assert(f.responses[f.replies-1][2]==ML_DENIED);
#endif
    request(1,1,4000,MA_WATCHDOG_STATUS);steps(24);
    assert(pad_calls==
#ifdef EXO_R228_PROFILE7_LAB
        11
#elif defined(EXO_R228_PROFILE14_LAB)
        16
#elif defined(EXO_LD16_INVENTORY)
        9
#else
        8
#endif
        &&f.responses[f.replies-1][2]==ML_DENIED);
  sd_route_test();
  for(unsigned cycle=1;cycle<=200;cycle++){
    memset(&f,0,sizeof f);
    assert(meapi_link_start(&f.link,f.rx,f.tx));hello(cycle);steps(24);
    assert(f.replies==1&&f.responses[0][1]==0&&f.responses[0][2]==ML_OK);
    request(0,1,cycle,EXO_PING);steps(24);assert(f.replies==2&&f.responses[1][2]==ML_OK);
    f.hold_tx=1;
    request(1,1,cycle,0);admit();steps(20);assert(f.t_pending);
    for(unsigned i=2;i<=5;i++){request(1,i,cycle,0);admit();}
    assert(f.link.mux.lanes[1].count==4);
    request(0,2,cycle,EXO_STATUS);admit();
    assert(f.link.mux.lanes[0].count==1);
    request(1,6,cycle,0);steps(20);assert(f.link.in==ML_READY);
    assert(f.link.mux.lanes[1].expected==6);
    f.hold_tx=0;steps(150);
    unsigned full=0,mgmt=0;
    for(unsigned i=2;i<f.replies;i++){
        if(f.responses[i][0]==1&&f.responses[i][1]==6&&f.responses[i][2]==ML_FULL)++full;
        if(f.responses[i][0]==0&&f.responses[i][1]==2&&f.responses[i][2]==ML_OK)++mgmt;
    }
    assert(full==1&&mgmt==1&&f.link.mux.lanes[1].expected==6);
    request(1,6,cycle,0);steps(30);assert(f.responses[f.replies-1][2]==ML_DENIED);
    request(0,3,cycle,EXO_REBOOT);steps(30);assert(f.responses[f.replies-1][2]==ML_DENIED);
    request(0,4,cycle,EXO_STATUS);f.request[MEAPI_MUX_FRAME-1]=1;
    steps(30);assert(f.link.phase==ML_OFF);
    assert(meapi_link_start(&f.link,f.rx,f.tx));hello(cycle);steps(30);assert(f.link.phase==ML_OFF);
    assert(meapi_link_start(&f.link,f.rx,f.tx));hello(cycle+1000);steps(24);
    /* A new client on the same cable does not need a device reset. */
    assert(ms_offer(&f.link.screen,f.rx,MS_SIZE,cycle+1000));
    hello(cycle+3000);steps(24);
    assert(f.link.phase==ML_RUN&&f.link.generation==cycle+3000);
    assert(!f.link.screen.pixels&&f.responses[f.replies-1][1]==0);
    request(0,1,cycle+3000,EXO_PING);steps(24);
    assert(f.responses[f.replies-1][2]==ML_OK);
    f.stop_wait=1;meapi_link_cancel(&f.link);steps(10);
    assert(f.link.phase==ML_STOP&&f.link.rx==f.rx);
    f.stop_wait=0;step();assert(f.link.phase==ML_OFF);
    assert(meapi_link_start(&f.link,f.rx,f.tx));hello(cycle+2000);f.short_rx=1;steps(30);assert(f.link.phase==ML_OFF);
  }
  puts("MEAPI link: 200 simulated sessions PASS");
}
