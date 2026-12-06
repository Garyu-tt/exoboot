/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_AHCI_DEVICE_H
#define EXO_AHCI_DEVICE_H
#include "pci_cf8.h"
#include "../storage/ahci_mmio.h"
/* Runtime-facing composition of the existing single-port prototype.
 * The caller must register traps and reserve a dedicated MMIO window.
 * Callback receives logical INTx level transitions, not a physical IRQ.
 * Caller serializes access, freezes guest mappings during commands, and
 * guarantees nonaliasing trusted bounce memory. No reentrant callbacks. */
typedef void (*exo_intx_set)(void *,unsigned);
struct exo_ahci_device {
    struct exo_pci_ahci pci;
    struct exo_pci_cf8 cfg;
    struct exo_hba hba;
    uint32_t aperture;
    exo_intx_set set_irq;
    void *irq_ctx;
    unsigned irq;
    unsigned active;
};
static inline void exo_ahci_device_irq(struct exo_ahci_device *d)
{
    unsigned next=d->active&&exo_hba_irq(&d->hba,&d->pci);
    if(next!=d->irq){d->irq=next;d->set_irq(d->irq_ctx,next);}
}
/* Device identity and fixed MMIO window supplied by runtime, not by guest.
 * The structure must remain at its original address while active. */
static inline int exo_ahci_device_init(struct exo_ahci_device *d,
    const struct exo_gmem *mem,const struct exo_media_bus *media,
    void *bounce,size_t capacity,uint16_t vendor,uint16_t device,
    unsigned bus,unsigned slot,unsigned function,uint32_t aperture,
    exo_intx_set irq,void *ctx)
{
    if(!d||!irq||!aperture||!exo_gmem_valid(mem))return -1;
    for(size_t i=0;i<mem->count;i++)
        if(exo_ahci_overlap(aperture,EXO_PCI_BAR5_SIZE,mem->regions[i].base,mem->regions[i].size))
            return -1;
    struct exo_pci_ahci p;
    struct exo_hba h;
    if(exo_pci_ahci_init(&p,vendor,device,aperture)||
       exo_hba_init(&h,mem,media,bounce,capacity)||bus>255||slot>31||function>7)
        return -1;
    *d=(struct exo_ahci_device){.pci=p,.hba=h,.aperture=aperture,
        .set_irq=irq,.irq_ctx=ctx,.active=1};
    if(exo_pci_cf8_init(&d->cfg,&d->pci,bus,slot,function))return -1;
    irq(ctx,0);return 0;
}
/* A BAR size probe is supported; relocation beyond the reserved window
 * is rejected without changing live address decoding. */
static inline int exo_ahci_device_io(struct exo_ahci_device *d,
    unsigned port,unsigned width,int write,uint32_t *value)
{
    if(!d||!d->active||!value)return -1;
    if(write&&port==0xcfc&&width==4&&exo_pci_cf8_select(&d->cfg)&&
       (d->cfg.address&0xfcu)==0x24&&*value!=UINT32_MAX&&
       (*value&~(EXO_PCI_BAR5_SIZE-1u))!=d->aperture)return -1;
    int rc=exo_pci_cf8_io(&d->cfg,port,width,write,value);
    exo_ahci_device_irq(d);return rc;
}
static inline int exo_ahci_device_mmio(struct exo_ahci_device *d,
    uint64_t addr,unsigned width,int write,uint32_t *value)
{
    if(!d||!d->active)return -1;
    int rc=exo_hba_mmio(&d->hba,&d->pci,addr,width,write,value);
    exo_ahci_device_irq(d);return rc;
}
/* Deassert before releasing mappings. The runtime must separately flush
 * and detach the backing media and unregister traps. */
static inline void exo_ahci_device_stop(struct exo_ahci_device *d)
{
    if(!d||!d->active)return;
    d->active=0;exo_ahci_device_irq(d);
}
#endif
