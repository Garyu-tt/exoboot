/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_AHCI_DUAL_DEVICE_H
#define EXO_AHCI_DUAL_DEVICE_H
#include "ahci_device.h"
#include "../storage/ahci_dual.h"
/* Two-port counterpart to the single-port runtime adapter. Caller
 * reserves BDF/MMIO, freezes guest execution and mappings, and owns
 * nonaliasing bounce storage. Keep object at a stable address.
 * No reentrant callbacks, hotplug or physical IRQ/DMA. */
struct exo_ahci_dual_device {
    struct exo_pci_ahci pci;
    struct exo_pci_cf8 cfg;
    struct exo_hba_dual hba;
    uint32_t aperture;
    exo_intx_set set_irq;
    void *irq_ctx;
    unsigned irq,active;
};
static inline void exo_dual_device_irq(struct exo_ahci_dual_device *d)
{
    unsigned next=d->active&&exo_dual_irq(&d->hba,&d->pci);
    if(next!=d->irq){d->irq=next;d->set_irq(d->irq_ctx,next);}
}
static inline int exo_dual_device_init(struct exo_ahci_dual_device *d,
    const struct exo_gmem *mem,const struct exo_media_bus *media,
    void *bounce,size_t capacity,uint16_t vendor,uint16_t device,
    unsigned bus,unsigned slot,unsigned function,uint32_t aperture,
    exo_intx_set irq,void *ctx)
{
    if(!d||!irq||!aperture||!exo_gmem_valid(mem)||bus>255||slot>31||function>7)return -1;
    for(size_t i=0;i<mem->count;i++)
        if(exo_ahci_overlap(aperture,EXO_PCI_BAR5_SIZE,mem->regions[i].base,mem->regions[i].size))return -1;
    struct exo_pci_ahci p;
    struct exo_hba_dual h;
    if(exo_pci_ahci_init(&p,vendor,device,aperture)||
       exo_dual_init(&h,mem,media,bounce,capacity))return -1;
    *d=(struct exo_ahci_dual_device){.pci=p,.hba=h,.aperture=aperture,
        .set_irq=irq,.irq_ctx=ctx,.active=1};
    if(exo_pci_cf8_init(&d->cfg,&d->pci,bus,slot,function))return -1;
    irq(ctx,0);return 0;
}
static inline int exo_dual_device_io(struct exo_ahci_dual_device *d,
    unsigned port,unsigned width,int write,uint32_t *value)
{
    if(!d||!d->active||!value)return -1;
    if(write&&port==0xcfc&&width==4&&exo_pci_cf8_select(&d->cfg)&&
       (d->cfg.address&0xfcu)==0x24&&*value!=UINT32_MAX&&
       (*value&~(EXO_PCI_BAR5_SIZE-1u))!=d->aperture)return -1;
    int rc=exo_pci_cf8_io(&d->cfg,port,width,write,value);
    exo_dual_device_irq(d);return rc;
}
static inline int exo_dual_device_mmio(struct exo_ahci_dual_device *d,
    uint64_t addr,unsigned width,int write,uint32_t *value)
{
    if(!d||!d->active)return -1;
    int rc=exo_dual_mmio(&d->hba,&d->pci,addr,width,write,value);
    exo_dual_device_irq(d);return rc;
}
/* Offset-relative byte interface for a runtime MMIO mapping.
 * Return nonzero on success. Rejected reads preserve output. */
static inline int exo_dual_device_read(void *ctx,uint64_t offset,uint8_t *bytes,size_t size)
{
    struct exo_ahci_dual_device *d=ctx;uint32_t v;
    if(!d||!bytes||size!=4||offset>=EXO_PCI_BAR5_SIZE||
       exo_dual_device_mmio(d,(uint64_t)d->aperture+offset,4,0,&v))return 0;
    exo_ahci_put32(bytes,v);return 1;
}
static inline int exo_dual_device_write(void *ctx,uint64_t offset,const uint8_t *bytes,size_t size)
{
    struct exo_ahci_dual_device *d=ctx;
    if(!d||!bytes||size!=4||offset>=EXO_PCI_BAR5_SIZE)return 0;
    uint32_t v=exo_ahci_le32(bytes);
    return !exo_dual_device_mmio(d,(uint64_t)d->aperture+offset,4,1,&v);
}
static inline void exo_dual_device_stop(struct exo_ahci_dual_device *d)
{
    if(!d||!d->active)return;
    d->active=0;exo_dual_device_irq(d);
}
#endif
