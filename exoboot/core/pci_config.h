/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_PCI_CONFIG_H
#define EXO_PCI_CONFIG_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>
/* A minimal PCI type-0 configuration function. Caller assigns device IDs
 * and a nonconflicting guest MMIO range. Not PCI bus enumeration or MMIO
 * dispatch. No physical PCI access, bridge, MSI/MSI-X, or 64-bit BAR. */
#define EXO_PCI_BAR5_SIZE 4096u
struct exo_pci_ahci {
    uint16_t vendor,device,command;
    uint32_t bar5;
    unsigned probing;
};
static inline int exo_pci_ahci_init(struct exo_pci_ahci *s,uint16_t vendor,
    uint16_t device,uint32_t bar)
{
    if(!s||!vendor||vendor==0xffff||!device||device==0xffff||
       bar%EXO_PCI_BAR5_SIZE)return -1;
    *s=(struct exo_pci_ahci){vendor,device,0,bar,0};return 0;
}
static inline uint32_t exo_pci_dword(const struct exo_pci_ahci *s,unsigned off)
{
    switch(off){
    case 0:return s->vendor|((uint32_t)s->device<<16);
    case 4:return s->command;
    case 8:return 0x01060100u; /* class SATA / AHCI programming interface */
    case 0x24:return s->probing?~(EXO_PCI_BAR5_SIZE-1u):s->bar5;
    case 0x3c:return 0x000001ffu; /* INTA, no assigned IRQ line */
    default:return 0;
    }
}
static inline int exo_pci_access(unsigned off,unsigned width)
{return (width==1||width==2||width==4)&&off<256&&!(off%width)&&width<=256-off;}
static inline int exo_pci_read(const struct exo_pci_ahci *s,unsigned off,
    unsigned width,uint32_t *out)
{
    if(!s||!out||!exo_pci_access(off,width))return -1;
    uint32_t v=exo_pci_dword(s,off&~3u)>>((off&3u)*8);
    *out=width==4?v:v&((1u<<(width*8))-1u);return 0;
}
static inline int exo_pci_write(struct exo_pci_ahci *s,unsigned off,
    unsigned width,uint32_t value)
{
    if(!s||!exo_pci_access(off,width))return -1;
    /* Command memory-space, bus-master and interrupt-disable bits only. */
    if(off<6&&off>=4){
        uint32_t shift=(off-4)*8;
        uint32_t mask=width>=2?0xffffu:0xffu<<shift;
        s->command=(uint16_t)(((s->command&~mask)|((value<<shift)&mask))&0x0406u);
    }else if(off==0x24&&width==4){
        if(value==UINT32_MAX)s->probing=1;
        else{s->bar5=value&~(EXO_PCI_BAR5_SIZE-1u);s->probing=0;}
    }else if(off>=0x24&&off<0x28)return -1;
    return 0;
}
/* Check programmed aperture; guest runtime must additionally reserve
 * address space and disallow conflicts with RAM or other devices. */
static inline int exo_pci_mmio_offset(const struct exo_pci_ahci *s,
    uint64_t addr,unsigned width,uint32_t *out)
{
    if(!s||!out||!(s->command&2)||s->probing||!s->bar5||
       width!=4||addr%4||addr<s->bar5||
       addr-s->bar5>EXO_PCI_BAR5_SIZE-width)return -1;
    *out=(uint32_t)(addr-s->bar5);return 0;
}
#endif
