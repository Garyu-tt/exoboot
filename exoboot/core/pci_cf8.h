/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_PCI_CF8_H
#define EXO_PCI_CF8_H
#include "pci_config.h"
/* x86 PCI configuration mechanism #1, one explicitly assigned function.
 * The runtime owns port trapping and serialization; no physical port I/O.
 * A synthetic bus has no bridges or implicit host devices. */
struct exo_pci_cf8 {
    struct exo_pci_ahci *device;
    uint32_t address;
    uint8_t bus,slot,function;
};
static inline int exo_pci_cf8_init(struct exo_pci_cf8 *b,struct exo_pci_ahci *d,
    unsigned bus,unsigned slot,unsigned function)
{
    if(!b||!d||bus>255||slot>31||function>7)return -1;
    *b=(struct exo_pci_cf8){d,0,(uint8_t)bus,(uint8_t)slot,(uint8_t)function};
    return 0;
}
static inline int exo_pci_cf8_select(const struct exo_pci_cf8 *b)
{
    return (b->address&UINT32_C(0x80000000))&&
        ((b->address>>16)&255)==b->bus&&
        ((b->address>>11)&31)==b->slot&&
        ((b->address>>8)&7)==b->function;
}
static inline int exo_pci_cf8_io(struct exo_pci_cf8 *b,unsigned port,
    unsigned width,int write,uint32_t *v)
{
    if(!b||!b->device||!v||(width!=1&&width!=2&&width!=4))return -1;
    if(port==0xcf8&&width==4){
        if(write)b->address=*v&UINT32_C(0x80fffffc);
        else *v=b->address;
        return 0;
    }
    if(port<0xcfc||port>0xcff||port%width||width>0xd00-port)return -1;
    if(!exo_pci_cf8_select(b)){
        if(!write)*v=width==4?UINT32_MAX:(1u<<(width*8))-1u;
        return 0;
    }
    unsigned off=(b->address&0xfcu)+(port-0xcfc);
    return write?exo_pci_write(b->device,off,width,*v):
        exo_pci_read(b->device,off,width,v);
}
#endif
