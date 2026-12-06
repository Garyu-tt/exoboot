/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/storage/ahci_mmio.h"
static unsigned char ram[16384],disk[4096],bounce[1024];
static unsigned reads,writes;
static int rd(void *c,uint64_t o,void *p,size_t n)
{(void)c;assert(o<=sizeof disk&&n<=sizeof disk-o);reads++;memcpy(p,disk+o,n);return 0;}
static int wr(void *c,uint64_t o,const void *p,size_t n)
{(void)c;assert(o<=sizeof disk&&n<=sizeof disk-o);writes++;memcpy(disk+o,p,n);return 0;}
static int fl(void *c){(void)c;return 0;}
static void setup(unsigned command,unsigned write,unsigned target)
{
    memset(ram+1024,0,1024);memset(ram+4096,0,256);
    exo_ahci_put32(ram+1024,5|(write?64:0)|(1u<<16));
    exo_ahci_put32(ram+1032,4096);
    ram[4096]=0x27;ram[4097]=0x80;ram[4098]=(unsigned char)command;
    ram[4103]=0x40;ram[4108]=1;
    exo_ahci_put32(ram+4224,target);
    exo_ahci_put32(ram+4236,0x800001ff);
}
static void w(struct exo_hba *h,struct exo_pci_ahci *p,unsigned off,uint32_t v)
{assert(!exo_hba_mmio(h,p,p->bar5+off,4,1,&v));}
static uint32_t r(struct exo_hba *h,struct exo_pci_ahci *p,unsigned off)
{uint32_t v;assert(!exo_hba_mmio(h,p,p->bar5+off,4,0,&v));return v;}
int main(void)
{
    const struct exo_block_ops ops={rd,wr,fl};struct exo_block d={&ops,0,8,512,0};
    struct exo_media_bus bus={0};assert(!exo_media_attach(&bus,0,&d));
    struct exo_gmem_region region={0,sizeof ram,ram,3};struct exo_gmem mem={&region,1};
    struct exo_hba h;struct exo_pci_ahci p;uint32_t v=0;
    assert(!exo_hba_init(&h,&mem,&bus,bounce,sizeof bounce));
    assert(!exo_pci_ahci_init(&p,1,2,0x100000));
    assert(exo_hba_mmio(&h,&p,0x100000,4,0,&v)==-1);
    assert(!exo_pci_write(&p,4,2,2));
    assert(r(&h,&p,0xc)==1&&r(&h,&p,0x124)==0x101);
    w(&h,&p,0x100,1024);w(&h,&p,0x108,2048);
    w(&h,&p,0x118,17);w(&h,&p,0x114,EXO_PX_EVENTS);w(&h,&p,4,EXO_HBA_IE);
    setup(0x25,0,8192);w(&h,&p,0x138,1);
    assert(!reads&&(r(&h,&p,0x110)&EXO_PX_HBFS)&&exo_hba_irq(&h,&p));
    w(&h,&p,0x110,UINT32_MAX);assert(!exo_hba_irq(&h,&p));
    assert(!exo_pci_write(&p,4,2,6));memset(ram+8192,0x5a,512);
    setup(0x35,1,8192);w(&h,&p,0x138,1);
    assert(writes==1&&disk[0]==0x5a&&r(&h,&p,0x138)==0);
    assert(exo_ahci_le32(ram+1028)==512&&ram[2048+0x40]==0x34);
    assert((r(&h,&p,0x110)&(EXO_PX_DHRS|EXO_PX_DPS))==(EXO_PX_DHRS|EXO_PX_DPS));
    assert(exo_hba_irq(&h,&p));assert(!exo_pci_write(&p,4,2,0x406));assert(!exo_hba_irq(&h,&p));
    assert(!exo_pci_write(&p,4,2,6));w(&h,&p,0x110,UINT32_MAX);
    setup(0x25,0,8192);memset(ram+8192,0,512);w(&h,&p,0x138,1);
    assert(reads==1&&ram[8192]==0x5a);
    w(&h,&p,0x110,UINT32_MAX);setup(0x25,0,2048);w(&h,&p,0x138,1);
    assert(reads==1&&(r(&h,&p,0x110)&EXO_PX_HBFS));
    w(&h,&p,0x110,UINT32_MAX);setup(0x25,0,1536);w(&h,&p,0x138,1);
    assert(reads==1&&(r(&h,&p,0x110)&EXO_PX_HBFS));
    w(&h,&p,0x110,UINT32_MAX);w(&h,&p,0x138,2);
    assert(reads==1&&(r(&h,&p,0x110)&EXO_PX_HBFS));
    w(&h,&p,4,1);assert(!r(&h,&p,0x110)&&!r(&h,&p,0x100)&&!exo_hba_irq(&h,&p));
    puts("AHCI PCI MMIO synchronous command path PASS");return 0;
}
