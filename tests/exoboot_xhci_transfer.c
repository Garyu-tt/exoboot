/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/storage/xhci_transfer.h"
struct disk {unsigned char data[512];unsigned reads,writes;};
static int rd(void *c,uint64_t off,void *buf,size_t n)
{struct disk *d=c;assert(!off&&n==512);memcpy(buf,d->data,n);++d->reads;return 0;}
static int wr(void *c,uint64_t off,const void *buf,size_t n)
{struct disk *d=c;assert(!off&&n==512);memcpy(d->data,buf,n);++d->writes;return 0;}
static int fl(void *c){(void)c;return 0;}
static void normal(unsigned char *p,uint64_t addr,unsigned n)
{
    exo_xr_put32(p,(uint32_t)addr);exo_xr_put32(p+4,(uint32_t)(addr>>32));
    exo_xr_put32(p+8,n);exo_xr_put32(p+12,(1u<<10)|(1u<<5)|1u);
}
static void cbw(unsigned char *p,unsigned op,int in)
{
    memset(p,0,31);exo_bot_put32(p,0x43425355u);exo_bot_put32(p+4,42);
    exo_bot_put32(p+8,512);p[12]=in?0x80:0;p[14]=10;p[15]=(unsigned char)op;p[23]=1;
}
int main(void)
{
    unsigned char cmd[64]={0},event[256]={0},out[64]={0},in[64]={0};
    unsigned char data[1024]={0},bounce[512];
    struct exo_gmem_region regions[]={
        {0x1000,sizeof cmd,cmd,EXO_GMEM_READ},
        {0x2000,sizeof event,event,3},
        {0x3000,sizeof out,out,EXO_GMEM_READ},
        {0x4000,sizeof in,in,EXO_GMEM_READ},
        {0x5000,sizeof data,data,3}};
    struct exo_gmem ram={regions,5};
    struct exo_xr r={0};struct exo_xhci_registers regs;
    assert(!exo_xhci_init(&regs,0x1234,0x5678,0x10000000));
    assert(!exo_xhci_write(&regs,0x58,1));
    assert(!exo_xhci_port_link(&regs,0,1));
    assert(!exo_xhci_write(&regs,0x420,EXO_XHCI_PP|EXO_XHCI_PR));
    assert(!exo_xr_init(&r,&ram,0x1000,4,1,0x2000,16));
    assert(!exo_xr_bind_slots(&r,&regs));
    /* Provider fixture: already addressed slot and configured device.
     * No assertion that the actual guest has enumerated the device. */
    r.slots[0]=(struct exo_xr_slot){EXO_XR_SLOT_ADDRESSED,1,0,1};
    struct exo_msc_device dev;assert(!exo_msc_init(&dev,0x1234,0x5678));
    unsigned char setaddr[8]={0,5,7,0,0,0,0,0},setcfg[8]={0,9,1,0,0,0,0,0};
    size_t used;assert(!exo_msc_control(&dev,setaddr,8,NULL,0,&used));
    exo_msc_status_complete(&dev,1);
    assert(!exo_msc_control(&dev,setcfg,8,NULL,0,&used));
    struct disk disk={0};const struct exo_block_ops ops={rd,wr,fl};
    struct exo_block block={&ops,&disk,1,512,0};struct exo_rm_manager media={0};
    uint64_t gen;assert(!exo_rm_insert(&media,0,&block,1,&gen));
    struct exo_xt a,b;
    assert(!exo_xt_init(&a,&r,&dev,&media,1,2,0x3000,4,1,bounce,sizeof bounce));
    assert(!exo_xt_init(&b,&r,&dev,&media,1,3,0x4000,4,1,bounce,sizeof bounce));
    assert(exo_xt_step(&a)==EXO_XR_EMPTY);
    cbw(data,0x2a,0);normal(out,0x5000,31);
    assert(!exo_xt_step(&a));
    memset(data+512,0x5a,512);normal(out+16,0x5200,512);
    regions[1].permissions=EXO_GMEM_READ;
    assert(exo_xt_step(&a)==EXO_XR_INVALID&&!disk.writes&&a.index==1);
    regions[1].permissions=3;
    normal(out+16,0x2000,512);
    assert(exo_xt_step(&a)==EXO_XR_INVALID&&!disk.writes&&a.index==1);
    normal(out+16,0x5200,512);
    assert(!exo_xt_step(&a)&&disk.writes==1);
    normal(in,0x5000,64);
    assert(!exo_xt_step(&b)&&exo_bot_get32(data)==0x53425355u&&data[12]==0);
    assert(exo_xr_le32(event+2*16+8)==((13u<<24)|51u));
    cbw(data,0x28,1);normal(out+32,0x5000,31);
    assert(!exo_xt_step(&a));
    memset(data+512,0,512);normal(in+16,0x5200,512);
    assert(!exo_xt_step(&b)&&disk.reads==1&&data[512]==0x5a&&data[1023]==0x5a);
    normal(in+32,0x5000,13);assert(!exo_xt_step(&b)&&data[12]==0);
    assert(r.pending==6);
    assert(exo_xr_le32(event+4*16+12)==((1u<<24)|(3u<<16)|(32u<<10)|1u));
    assert(!exo_xr_ack(&r,6));
    normal(out+48,0x5000,31);memset(data,0,31);
    assert(!exo_xt_step(&a)&&a.stalled&&dev.halt_out);
    assert(exo_xt_step(&a)==EXO_XR_INVALID&&disk.writes==1);
    puts("xHCI bulk ring to MSC/SCSI synthetic disk: PASS");return 0;
}
