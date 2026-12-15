/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/storage/usb_msc_bot.h"
struct mem {unsigned char data[512];unsigned writes,reads;};
static int rd(void *ctx,uint64_t off,void *p,size_t n)
{struct mem *m=ctx;assert(!off&&n==512);memcpy(p,m->data,n);++m->reads;return 0;}
static int wr(void *ctx,uint64_t off,const void *p,size_t n)
{struct mem *m=ctx;assert(!off&&n==512);memcpy(m->data,p,n);++m->writes;return 0;}
static int fl(void *ctx){(void)ctx;return 0;}
static void cbw(unsigned char *p,unsigned lun,unsigned op,unsigned len,unsigned in,unsigned bytes)
{
    memset(p,0,31);exo_bot_put32(p,0x43425355u);exo_bot_put32(p+4,0x12345678u);
    exo_bot_put32(p+8,bytes);p[12]=in?0x80:0;p[13]=(unsigned char)lun;
    p[14]=(unsigned char)len;p[15]=(unsigned char)op;
}
static void csw(struct exo_bot *b,unsigned status,unsigned residue)
{
    unsigned char p[13];
    assert(!exo_bot_status(b,p,sizeof p));
    assert(exo_bot_get32(p)==0x53425355u&&exo_bot_get32(p+4)==0x12345678u);
    assert(p[12]==status&&exo_bot_get32(p+8)==residue);
}
int main(void)
{
    struct mem d={0},e={0};
    const struct exo_block_ops ops={rd,wr,fl};
    struct exo_block disk={&ops,&d,1,512,0},second={&ops,&e,1,512,0};
    struct exo_rm_manager m={0};struct exo_bot b={0};
    uint64_t g,h;assert(!exo_rm_insert(&m,0,&disk,1,&g));
    assert(!exo_rm_insert(&m,1,&second,2,&h));
    unsigned char p[31],buf[512];size_t used;
    cbw(p,0,0x12,6,1,64);p[19]=36;
    assert(!exo_bot_begin(&b,&m,p,31));
    assert(!exo_bot_execute(&b,&m,EXO_RS_IN,buf,sizeof buf,&used)&&used==36);
    csw(&b,0,28);
    cbw(p,1,0x2a,10,0,512);p[23]=1;memset(buf,0x6a,sizeof buf);
    assert(!exo_bot_begin(&b,&m,p,31));
    assert(!exo_bot_execute(&b,&m,EXO_RS_OUT,buf,512,&used)&&used==512);
    csw(&b,0,0);assert(!d.writes&&e.writes==1);
    for(size_t n=0;n<512;++n){
        assert(!exo_bot_begin(&b,&m,p,31));
        assert(!exo_bot_execute(&b,&m,EXO_RS_OUT,buf,n,&used)&&!used);
        csw(&b,2,512);assert(b.state==EXO_BOT_RESET_REQUIRED);
        assert(exo_bot_begin(&b,&m,p,31)==-1);exo_bot_reset(&b);
    }
    assert(e.writes==1);
    cbw(p,1,0x28,10,1,512);p[23]=1;
    assert(!exo_bot_begin(&b,&m,p,31));memset(buf,0,sizeof buf);
    assert(!exo_bot_execute(&b,&m,EXO_RS_IN,buf,512,&used)&&used==512);
    csw(&b,0,0);assert(buf[0]==0x6a&&e.reads==1);
    cbw(p,1,0x2a,10,0,512);p[23]=1;
    assert(!exo_bot_begin(&b,&m,p,31));
    assert(!exo_rm_request_eject(&m,1,h)&&!exo_rm_ack_quiesced(&m,1,h)&&!exo_rm_finish_eject(&m,1,h));
    assert(!exo_rm_insert(&m,1,&second,2,&h));
    assert(!exo_bot_execute(&b,&m,EXO_RS_OUT,buf,512,&used)&&!used);
    csw(&b,1,512);assert(e.writes==1);
    cbw(p,0,0x28,10,1,512);p[23]=2;
    assert(!exo_bot_begin(&b,&m,p,31));csw(&b,2,512);exo_bot_reset(&b);
    cbw(p,0,0x00,6,0,0);
    assert(!exo_bot_begin(&b,&m,p,31));
    assert(!exo_bot_execute(&b,&m,EXO_RS_NONE,NULL,0,&used)&&!used);csw(&b,0,0);
    for(size_t n=0;n<31;++n){
        assert(exo_bot_begin(&b,&m,p,n)==-1&&b.state==EXO_BOT_RESET_REQUIRED);
        exo_bot_reset(&b);
    }
    cbw(p,2,0x00,6,0,0);
    assert(exo_bot_begin(&b,&m,p,31)==-1);exo_bot_reset(&b);
    cbw(p,0,0x2a,10,0,512);p[23]=1;
    assert(!exo_bot_begin(&b,&m,p,31));exo_bot_reset(&b);
    assert(exo_bot_execute(&b,&m,EXO_RS_OUT,buf,512,&used)==-1&&!d.writes);
    puts("MSC BOT transaction core: PASS");return 0;
}
