/* SPDX-License-Identifier: GPL-2.0-only */
#include "../exoboot/remote/usb_passive.h"
#include <assert.h>
#include <stdio.h>
struct mock{unsigned calls,receives,sends,stops;int wait,fail,short_read;uint32_t op,seq;uint8_t *rx;const uint8_t *tx;};
static int en(void *p){struct mock*m=p;m->calls++;return m->wait?EXOP_WAIT:EXOP_OK;}
static int rx(void*p,uint8_t*b,size_t n){struct mock*m=p;m->calls++;m->receives++;m->rx=b;assert(n==32);return EXOP_OK;}
static int rp(void*p,size_t*n){struct mock*m=p;m->calls++;if(m->wait)return EXOP_WAIT;if(m->fail)return EXOP_FAIL;exo_cmd_frame(m->rx,m->seq,m->op,0,0,0);*n=m->short_read?31:32;return EXOP_OK;}
static int tx(void*p,const uint8_t*b,size_t n){struct mock*m=p;m->calls++;m->sends++;m->tx=b;assert(n==32);return EXOP_OK;}
static int tp(void*p,size_t*n){struct mock*m=p;m->calls++;if(m->wait)return EXOP_WAIT;*n=32;return EXOP_OK;}
static int stop(void*p){struct mock*m=p;m->calls++;m->stops++;return m->wait?EXOP_WAIT:EXOP_OK;}
static void stat(void*p,uint32_t*a,uint32_t*b){(void)p;*a=2;*b=0;}
static const struct exo_passive_io io={en,rx,rp,tx,tp,stop,stat};
static void tick(struct exo_passive*s,struct mock*m){unsigned old=m->calls;exo_passive_step(s,&io,m);assert(m->calls-old<=1);}
int main(void){
 uint8_t a[32],b[32];struct exo_passive s={0};struct mock m={.seq=1,.op=EXO_PING};
 assert(exo_passive_start(&s,a,b));assert(!exo_passive_start(&s,a,b));
 m.wait=1;for(int i=0;i<1000;i++)tick(&s,&m);assert(s.phase==EXOP_ENUM);
 m.wait=0;tick(&s,&m);tick(&s,&m);assert(m.receives==1);
 m.wait=1;for(int i=0;i<1000;i++)tick(&s,&m);assert(m.receives==1&&s.phase==EXOP_RX_WAIT);
 m.wait=0;tick(&s,&m);tick(&s,&m);assert(m.sends==1&&exo_cmd_get(b+24)==7);
 m.wait=1;for(int i=0;i<1000;i++)tick(&s,&m);assert(m.sends==1&&s.phase==EXOP_TX_WAIT);
 m.wait=0;tick(&s,&m);
 for(uint32_t op=4;op<=12;op++){
   m.op=op;m.seq=s.seq;tick(&s,&m);tick(&s,&m);tick(&s,&m);
   assert(exo_cmd_get(b+16)==EXO_BAD_COMMAND);tick(&s,&m);
 }
 m.op=EXO_STATUS;m.seq=s.seq;tick(&s,&m);tick(&s,&m);tick(&s,&m);assert(exo_cmd_get(b+20)==2);tick(&s,&m);
 m.op=EXO_EXIT;m.seq=s.seq;tick(&s,&m);tick(&s,&m);tick(&s,&m);tick(&s,&m);assert(s.phase==EXOP_STOP);
 m.wait=1;tick(&s,&m);assert(s.rx==a&&!exo_passive_start(&s,a,b));
 m.wait=0;tick(&s,&m);assert(s.phase==EXOP_OFF&&!s.rx);
 assert(exo_passive_start(&s,a,b));m.seq=1;m.op=EXO_PING;m.short_read=1;
 tick(&s,&m);tick(&s,&m);tick(&s,&m);assert(s.phase==EXOP_STOP);tick(&s,&m);
 assert(exo_passive_start(&s,a,b));exo_passive_cancel(&s);tick(&s,&m);assert(s.phase==EXOP_OFF);
 puts("EXR passive discovery state machine PASS");
}
