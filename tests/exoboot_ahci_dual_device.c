/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/core/ahci_dual_device.h"
static unsigned char ram[32768],bounce[4096];
static unsigned calls,level,dreads,ireads;
static void irq(void *c,unsigned v){assert(c==ram);calls++;level=v;}
static int disk(void *c,uint64_t off,void *p,size_t n)
{(void)c;(void)off;dreads++;memset(p,0x44,n);return 0;}
static int iso(void *c,uint64_t off,void *p,size_t n)
{(void)c;(void)off;ireads++;memset(p,0x55,n);return 0;}
static void io(struct exo_ahci_dual_device *d,unsigned port,unsigned width,uint32_t v)
{assert(!exo_dual_device_io(d,port,width,1,&v));}
static void w(struct exo_ahci_dual_device *d,unsigned off,uint32_t v)
{unsigned char a[4];exo_ahci_put32(a,v);assert(exo_dual_device_write(d,off,a,4));}
static uint32_t r(struct exo_ahci_dual_device *d,unsigned off)
{unsigned char a[4];assert(exo_dual_device_read(d,off,a,4));return exo_ahci_le32(a);}
static void setup(unsigned optical)
{
    unsigned h=optical?2048:1024,t=optical?8192:4096;
    exo_ahci_put32(ram+h,(optical?0x25:5)|(1u<<16));
    exo_ahci_put32(ram+h+8,t);ram[t]=0x27;ram[t+1]=0x80;
    ram[t+2]=optical?0xa0:0x25;
    if(optical){ram[t+3]=1;ram[t+64]=0x28;ram[t+72]=1;}
    else{ram[t+7]=0x40;ram[t+12]=1;}
    exo_ahci_put32(ram+t+128,optical?20480:16384);
    exo_ahci_put32(ram+t+140,optical?2047:511);
}
int main(void)
{
    const struct exo_block_ops a={disk,0,0},b={iso,0,0};
    struct exo_block da={&a,0,8,512,1},ib={&b,0,4,2048,1};
    struct exo_media_bus bus={0};assert(!exo_media_attach(&bus,0,&da)&&!exo_media_attach(&bus,1,&ib));
    struct exo_gmem_region region={0,sizeof ram,ram,3};struct exo_gmem mem={&region,1};
    struct exo_ahci_dual_device d;unsigned char bytes[4]={1,2,3,4};
    assert(exo_dual_device_init(&d,&mem,&bus,bounce,sizeof bounce,1,2,0,5,0,4096,irq,ram)==-1&&!calls);
    assert(!exo_dual_device_init(&d,&mem,&bus,bounce,sizeof bounce,1,2,0,5,0,0x100000,irq,ram));
    assert(calls==1&&!level&&!exo_dual_device_read(&d,0,bytes,4)&&bytes[0]==1);
    io(&d,0xcf8,4,0x80002824);io(&d,0xcfc,4,UINT32_MAX);
    uint32_t v=0x200000;assert(exo_dual_device_io(&d,0xcfc,4,1,&v)==-1);
    io(&d,0xcfc,4,0x100000);io(&d,0xcf8,4,0x80002804);io(&d,0xcfc,2,6);
    assert(r(&d,0xc)==3);
    assert(!exo_dual_device_read(&d,4096,bytes,4)&&bytes[0]==1);
    assert(!exo_dual_device_write(&d,1,bytes,4));
    w(&d,0x100,1024);w(&d,0x108,3072);w(&d,0x118,17);w(&d,0x114,EXO_PX_EVENTS);
    w(&d,0x180,2048);w(&d,0x188,3328);w(&d,0x198,17);w(&d,0x194,EXO_PX_EVENTS);
    w(&d,4,EXO_HBA_IE);setup(0);setup(1);
    w(&d,0x138,1);assert(calls==2&&level&&dreads==1);
    w(&d,0x1b8,1);assert(calls==2&&ireads==1&&r(&d,8)==3);
    assert(ram[16384]==0x44&&ram[20480]==0x55);
    w(&d,0x110,UINT32_MAX);assert(calls==2&&level&&r(&d,8)==2);
    io(&d,0xcfc,2,0x406);assert(calls==3&&!level);
    io(&d,0xcfc,2,6);assert(calls==4&&level);
    w(&d,0x190,UINT32_MAX);assert(calls==5&&!level);
    w(&d,0x1b8,2);assert(calls==6&&level&&ireads==1);
    exo_dual_device_stop(&d);assert(calls==7&&!level);
    assert(!exo_dual_device_read(&d,0,bytes,4)&&bytes[0]==1);
    puts("Dual AHCI runtime device and shared INTx PASS");return 0;
}
