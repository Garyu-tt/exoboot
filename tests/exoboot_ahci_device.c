/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/core/ahci_device.h"
static unsigned char ram[8192],disk[4096],bounce[1024];
static unsigned irq_calls,irq_level,reads;
static void irq(void *ctx,unsigned level)
{assert(ctx==ram);irq_calls++;irq_level=level;}
static int rd(void *ctx,uint64_t off,void *p,size_t n)
{(void)ctx;assert(off<=sizeof disk&&n<=sizeof disk-off);reads++;memcpy(p,disk+off,n);return 0;}
static void io(struct exo_ahci_device *d,unsigned port,unsigned width,uint32_t v)
{assert(!exo_ahci_device_io(d,port,width,1,&v));}
static void mmio(struct exo_ahci_device *d,unsigned off,uint32_t v)
{assert(!exo_ahci_device_mmio(d,d->aperture+off,4,1,&v));}
int main(void)
{
    const struct exo_block_ops ops={rd,0,0};struct exo_block block={&ops,0,8,512,1};
    struct exo_media_bus bus={0};assert(!exo_media_attach(&bus,0,&block));
    struct exo_gmem_region region={0,sizeof ram,ram,3};struct exo_gmem mem={&region,1};
    struct exo_ahci_device d;uint32_t v=0;
    assert(exo_ahci_device_init(&d,&mem,&bus,bounce,sizeof bounce,1,2,0,5,0,4096,irq,ram)==-1);
    assert(!exo_ahci_device_init(&d,&mem,&bus,bounce,sizeof bounce,1,2,0,5,0,0x100000,irq,ram));
    assert(irq_calls==1&&!irq_level);
    io(&d,0xcf8,4,0x80002824);io(&d,0xcfc,4,UINT32_MAX);
    assert(!exo_ahci_device_io(&d,0xcfc,4,0,&v)&&v==0xfffff000);
    v=0x200000;assert(exo_ahci_device_io(&d,0xcfc,4,1,&v)==-1);
    io(&d,0xcfc,4,0x100000);
    io(&d,0xcf8,4,0x80002804);io(&d,0xcfc,2,6);
    mmio(&d,0x100,1024);mmio(&d,0x108,2048);mmio(&d,0x118,17);
    mmio(&d,0x114,EXO_PX_EVENTS);mmio(&d,4,EXO_HBA_IE);
    exo_ahci_put32(ram+1024,5|(1u<<16));exo_ahci_put32(ram+1032,4096);
    ram[4096]=0x27;ram[4097]=0x80;ram[4098]=0x25;ram[4103]=0x40;ram[4108]=1;
    exo_ahci_put32(ram+4224,6144);exo_ahci_put32(ram+4236,511);
    memset(disk,0x5a,512);mmio(&d,0x138,1);
    assert(reads==1&&ram[6144]==0x5a&&irq_calls==2&&irq_level);
    mmio(&d,0x114,EXO_PX_EVENTS);assert(irq_calls==2);
    io(&d,0xcfc,2,0x406);assert(irq_calls==3&&!irq_level);
    io(&d,0xcfc,2,6);assert(irq_calls==4&&irq_level);
    mmio(&d,0x110,UINT32_MAX);assert(irq_calls==5&&!irq_level);
    mmio(&d,0x138,1);assert(irq_calls==6&&irq_level&&reads==2);
    exo_ahci_device_stop(&d);assert(irq_calls==7&&!irq_level);
    exo_ahci_device_stop(&d);assert(irq_calls==7);
    assert(exo_ahci_device_mmio(&d,0x100000,4,0,&v)==-1);
    puts("AHCI runtime adapter and logical INTx transitions PASS");return 0;
}
