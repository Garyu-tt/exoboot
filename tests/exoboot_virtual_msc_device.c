/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/storage/virtual_msc_device.h"
static int read_disk(void *ctx,uint64_t off,void *p,size_t n)
{(void)ctx;assert(!off&&n==512);memset(p,0x42,n);return 0;}
static int control(struct exo_msc_device *d,unsigned bm,unsigned req,unsigned val,
    unsigned idx,unsigned len,void *buf,size_t cap,size_t *used)
{
    unsigned char s[8]={(unsigned char)bm,(unsigned char)req,
        (unsigned char)val,(unsigned char)(val>>8),(unsigned char)idx,
        (unsigned char)(idx>>8),(unsigned char)len,(unsigned char)(len>>8)};
    return exo_msc_control(d,s,sizeof s,buf,cap,used);
}
int main(void)
{
    struct exo_msc_device d;struct exo_rm_manager m={0};
    const struct exo_block_ops ops={read_disk,NULL,NULL};
    struct exo_block disk={&ops,NULL,1,512,1};uint64_t gen;
    assert(!exo_rm_insert(&m,0,&disk,1,&gen));
    assert(!exo_msc_init(&d,0x1234,0x5678));
    unsigned char buf[512],cbw[31]={0};size_t n;
    assert(!control(&d,0x80,6,0x100,0,8,buf,sizeof buf,&n)&&n==8&&buf[1]==1);
    assert(!control(&d,0x80,6,0x200,0,32,buf,sizeof buf,&n)&&n==32);
    assert(buf[14]==8&&buf[15]==6&&buf[16]==0x50&&buf[20]==0x81&&buf[27]==1);
    assert(control(&d,0,9,1,0,0,NULL,0,&n)==-1);
    assert(!control(&d,0,5,7,0,0,NULL,0,&n)&&!d.address);
    exo_msc_status_complete(&d,0);assert(!d.address);
    assert(!control(&d,0,5,7,0,0,NULL,0,&n));
    exo_msc_status_complete(&d,1);assert(d.address==7);
    assert(!control(&d,0,9,1,0,0,NULL,0,&n)&&d.configuration==1);
    assert(!control(&d,0xa1,0xfe,0,0,1,buf,sizeof buf,&n)&&n==1&&buf[0]==1);
    assert(control(&d,0xa1,0xfe,0,1,1,buf,sizeof buf,&n)==-1);
    exo_bot_put32(cbw,0x43425355u);exo_bot_put32(cbw+4,42);
    exo_bot_put32(cbw+8,512);cbw[12]=0x80;cbw[14]=10;cbw[15]=0x28;cbw[23]=1;
    assert(!exo_msc_bulk(&d,&m,1,cbw,sizeof cbw,&n)&&n==31);
    assert(!exo_msc_bulk(&d,&m,0x81,buf,sizeof buf,&n)&&n==512&&buf[0]==0x42);
    assert(!exo_msc_bulk(&d,&m,0x81,buf,sizeof buf,&n)&&n==13);
    assert(exo_bot_get32(buf)==0x53425355u&&exo_bot_get32(buf+4)==42&&!buf[12]);
    cbw[0]=0;assert(exo_msc_bulk(&d,&m,1,cbw,sizeof cbw,&n)==-1);
    assert(d.halt_in&&d.halt_out&&d.bot.state==EXO_BOT_RESET_REQUIRED);
    assert(!control(&d,0x21,0xff,0,0,0,NULL,0,&n)&&d.halt_in&&d.halt_out);
    assert(!control(&d,2,1,0,1,0,NULL,0,&n)&&!d.halt_out);
    assert(!control(&d,2,1,0,0x81,0,NULL,0,&n)&&!d.halt_in);
    exo_msc_bus_reset(&d);
    assert(!d.address&&!d.configuration&&d.bot.state==EXO_BOT_IDLE);
    puts("Virtual USB MSC device control/BOT proof: PASS");return 0;
}
