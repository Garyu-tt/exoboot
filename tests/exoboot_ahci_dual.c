/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/storage/ahci_dual.h"
static unsigned char ram[32768],bounce[4096];
static unsigned disk_reads,iso_reads;
static int disk(void *c,uint64_t o,void *p,size_t n)
{(void)c;(void)o;disk_reads++;memset(p,0x44,n);return 0;}
static int iso(void *c,uint64_t o,void *p,size_t n)
{(void)c;(void)o;iso_reads++;memset(p,0x55,n);return 0;}
static void w(struct exo_hba_dual *h,struct exo_pci_ahci *p,unsigned off,uint32_t v)
{assert(!exo_dual_mmio(h,p,p->bar5+off,4,1,&v));}
static uint32_t r(struct exo_hba_dual *h,struct exo_pci_ahci *p,unsigned off)
{uint32_t v;assert(!exo_dual_mmio(h,p,p->bar5+off,4,0,&v));return v;}
static void setup(unsigned optical,unsigned target)
{
    unsigned h=optical?2048:1024,t=optical?8192:4096;
    memset(ram+h,0,32);memset(ram+t,0,256);
    exo_ahci_put32(ram+h,(optical?0x25:5)|(1u<<16));exo_ahci_put32(ram+h+8,t);
    ram[t]=0x27;ram[t+1]=0x80;ram[t+2]=optical?0xa0:0x25;
    if(optical){ram[t+3]=1;ram[t+64]=0x28;ram[t+72]=1;}
    else{ram[t+7]=0x40;ram[t+12]=1;}
    exo_ahci_put32(ram+t+128,target);
    exo_ahci_put32(ram+t+140,(optical?2047:511)|0x80000000u);
}
int main(void)
{
    const struct exo_block_ops dops={disk,0,0},iops={iso,0,0};
    struct exo_block d={&dops,0,8,512,1},i={&iops,0,4,2048,1};
    struct exo_media_bus bus={0};assert(!exo_media_attach(&bus,0,&d)&&!exo_media_attach(&bus,1,&i));
    struct exo_gmem_region region={0,sizeof ram,ram,3};struct exo_gmem mem={&region,1};
    struct exo_hba_dual h;struct exo_pci_ahci p;
    assert(!exo_dual_init(&h,&mem,&bus,bounce,sizeof bounce));
    assert(!exo_pci_ahci_init(&p,1,2,0x100000)&&!exo_pci_write(&p,4,2,6));
    assert(r(&h,&p,0xc)==3&&r(&h,&p,0x124)==0x101&&r(&h,&p,0x1a4)==0xeb140101);
    w(&h,&p,0x100,1024);w(&h,&p,0x108,3072);w(&h,&p,0x118,17);w(&h,&p,0x114,EXO_PX_EVENTS);
    w(&h,&p,0x180,2048);w(&h,&p,0x188,3328);w(&h,&p,0x198,17);w(&h,&p,0x194,EXO_PX_EVENTS);
    w(&h,&p,4,EXO_HBA_IE);
    setup(0,16384);w(&h,&p,0x138,1);
    setup(1,20480);w(&h,&p,0x1b8,1);
    assert(disk_reads==1&&iso_reads==1&&ram[16384]==0x44&&ram[20480]==0x55);
    assert(ram[3072+64]==0x34&&ram[3328+64]==0x34);
    assert(exo_ahci_le32(ram+1028)==512&&exo_ahci_le32(ram+2052)==2048);
    assert(r(&h,&p,8)==3&&exo_dual_irq(&h,&p));
    w(&h,&p,0x110,UINT32_MAX);assert(r(&h,&p,8)==2&&exo_dual_irq(&h,&p));
    w(&h,&p,0x190,UINT32_MAX);assert(!r(&h,&p,8)&&!exo_dual_irq(&h,&p));
    w(&h,&p,0x1b8,2);assert(iso_reads==1&&(r(&h,&p,0x190)&EXO_PX_HBFS));
    w(&h,&p,0x190,UINT32_MAX);
    setup(0,2048);w(&h,&p,0x138,1);assert(disk_reads==1&&(r(&h,&p,0x110)&EXO_PX_HBFS));
    setup(1,1024);w(&h,&p,0x1b8,1);assert(iso_reads==1&&(r(&h,&p,0x190)&EXO_PX_HBFS));
    w(&h,&p,4,1);assert(!r(&h,&p,8)&&!r(&h,&p,0x100)&&!r(&h,&p,0x180));
    puts("Dual AHCI disk/optical MMIO PASS");return 0;
}
