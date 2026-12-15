/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_XHCI_REGISTERS_H
#define EXO_XHCI_REGISTERS_H
#include "../core/pci_config.h"

/* R05 isolated register model. Not registered on the guest PCI bus.
 * No command/event rings, transfer scheduling, IRQ, DMA or hardware I/O.
 * Run/Stop=1 is explicitly refused until these are implemented.
 * Caller serializes all model calls. */
#define EXO_XHCI_BAR_SIZE 0x4000u
#define EXO_XHCI_PORTS 2u
#define EXO_XHCI_CCS 1u
#define EXO_XHCI_PED 2u
#define EXO_XHCI_PR 16u
#define EXO_XHCI_PP (1u<<9)
#define EXO_XHCI_SPEED_HIGH (3u<<10)
#define EXO_XHCI_CSC (1u<<17)
#define EXO_XHCI_PEC (1u<<18)
#define EXO_XHCI_PRC (1u<<21)
#define EXO_XHCI_CHANGES (EXO_XHCI_CSC|EXO_XHCI_PEC|EXO_XHCI_PRC)
struct exo_xhci_pci {
    uint16_t vendor,device,command;
    uint32_t bar;
    unsigned probe;
};
struct exo_xhci_registers {
    struct exo_xhci_pci pci;
    uint32_t port[EXO_XHCI_PORTS], config;
};
static inline int exo_xhci_init(struct exo_xhci_registers *x,
    uint16_t vendor,uint16_t device,uint32_t bar)
{
    if(!x||!vendor||vendor==UINT16_MAX||!device||device==UINT16_MAX||
       (bar&(EXO_XHCI_BAR_SIZE-1u)))return -1;
    *x=(struct exo_xhci_registers){.pci={vendor,device,0,bar,0}};
    for(unsigned i=0;i<EXO_XHCI_PORTS;++i)x->port[i]=EXO_XHCI_PP;
    return 0;
}
static inline int exo_xhci_pci_read(const struct exo_xhci_registers *x,
    unsigned off,unsigned width,uint32_t *out)
{
    if(!x||!out||!exo_pci_access(off,width))return -1;
    uint32_t v=0;
    switch(off&~3u){
    case 0:v=x->pci.vendor|((uint32_t)x->pci.device<<16);break;
    case 4:v=x->pci.command;break;
    case 8:v=0x0c033000u;break; /* serial bus / USB / xHCI */
    case 0x10:v=x->pci.probe?~(EXO_XHCI_BAR_SIZE-1u):x->pci.bar;break;
    default:break;
    }
    v>>=(off&3u)*8;
    *out=width==4?v:v&((1u<<(width*8))-1u);
    return 0;
}
static inline int exo_xhci_pci_write(struct exo_xhci_registers *x,
    unsigned off,unsigned width,uint32_t value)
{
    if(!x||!exo_pci_access(off,width))return -1;
    if(off>=4&&off<6){
        unsigned shift=(off-4)*8;
        uint32_t mask=width>=2?0xffffu:0xffu<<shift;
        x->pci.command=(uint16_t)(((x->pci.command&~mask)|
            ((value<<shift)&mask))&0x0406u);
    }else if(off==0x10&&width==4){
        x->pci.probe=value==UINT32_MAX;
        if(!x->pci.probe)x->pci.bar=value&~(EXO_XHCI_BAR_SIZE-1u);
    }else if(off>=0x10&&off<0x14)return -1;
    return 0;
}
/* Provider reports USB2 high-speed link presence, not media insertion.
 * A future USB device adapter owns connection and enumeration lifecycle. */
static inline int exo_xhci_port_link(struct exo_xhci_registers *x,
    unsigned port,int attached)
{
    if(!x||port>=EXO_XHCI_PORTS||(attached!=0&&attached!=1))return -1;
    uint32_t p=x->port[port];
    if(!(p&EXO_XHCI_PP))return -1;
    if(!!(p&EXO_XHCI_CCS)==attached)return 0;
    if(attached)p|=EXO_XHCI_CCS|EXO_XHCI_SPEED_HIGH;
    else p&=~(EXO_XHCI_CCS|EXO_XHCI_PED|EXO_XHCI_SPEED_HIGH);
    x->port[port]=p|EXO_XHCI_CSC;return 0;
}
static inline int exo_xhci_port_index(unsigned off)
{
    if(off<0x420u||off>=0x420u+16u*EXO_XHCI_PORTS||(off-0x420u)%16u)
        return -1;
    return (int)((off-0x420u)/16u);
}
static inline int exo_xhci_read(const struct exo_xhci_registers *x,
    unsigned off,uint32_t *out)
{
    if(!x||!out||off%4||off>=EXO_XHCI_BAR_SIZE)return -1;
    int port=exo_xhci_port_index(off);
    if(port>=0){*out=x->port[port];return 0;}
    uint32_t v;
    switch(off){
    case 0x00:v=0x01000020u;break; /* CAPLENGTH=32, HCIVERSION=1.0 */
    case 0x04:v=(EXO_XHCI_PORTS<<24)|(1u<<8)|2u;break;
    case 0x08:case 0x0c:v=0;break;
    case 0x10:v=8u;break; /* PPC: modeled per-port power */
    case 0x14:v=0x1000;break; /* doorbell offset, not implemented */
    case 0x18:v=0x2000;break; /* runtime offset, not implemented */
    case 0x1c:v=0;break;
    case 0x20:v=0;break; /* halted, Run unsupported */
    case 0x24:v=1;break; /* HCHalted */
    case 0x28:v=1;break; /* 4 KiB page */
    case 0x58:v=x->config;break;
    default:return -1;
    }
    *out=v;return 0;
}
static inline int exo_xhci_write(struct exo_xhci_registers *x,
    unsigned off,uint32_t value)
{
    if(!x||off%4||off>=EXO_XHCI_BAR_SIZE)return -1;
    int port=exo_xhci_port_index(off);
    if(port>=0){
        /* Synchronous model of power/reset and W1C only. Reject link state,
         * wake, suspend and other unimplemented controls. */
        if(value&~(EXO_XHCI_PP|EXO_XHCI_PR|EXO_XHCI_PED|EXO_XHCI_CHANGES))
            return -1;
        uint32_t p=x->port[port]&~(value&EXO_XHCI_CHANGES);
        if(!(value&EXO_XHCI_PP)){
            if(value&EXO_XHCI_PR)return -1;
            unsigned changed=p&EXO_XHCI_CCS;
            p&=EXO_XHCI_CHANGES;
            if(changed)p|=EXO_XHCI_CSC;
        }else{
            p|=EXO_XHCI_PP;
            if(value&EXO_XHCI_PED){
                if(p&EXO_XHCI_PED)p|=EXO_XHCI_PEC;
                p&=~EXO_XHCI_PED;
            }
            if(value&EXO_XHCI_PR){
                if(!(p&EXO_XHCI_CCS))return -1;
                p|=EXO_XHCI_PED|EXO_XHCI_PRC;
            }
        }
        x->port[port]=p;return 0;
    }
    if(off==0x20){
        if(value==0)return 0;
        if(value!=2)return -1; /* HCRST only, no fake Run */
        x->config=0;
        for(unsigned i=0;i<EXO_XHCI_PORTS;++i){
            uint32_t p=x->port[i]&(EXO_XHCI_CCS|EXO_XHCI_SPEED_HIGH|EXO_XHCI_PP);
            x->port[i]=p|((p&EXO_XHCI_CCS)?EXO_XHCI_CSC:0);
        }
        return 0;
    }
    if(off==0x58&&value<=2){x->config=value;return 0;}
    return -1;
}
static inline int exo_xhci_mmio(struct exo_xhci_registers *x,
    uint64_t addr,unsigned width,int write,uint32_t *value)
{
    if(!x||!value||!(x->pci.command&2)||x->pci.probe||!x->pci.bar||
       width!=4||addr%4||addr<x->pci.bar||
       addr-x->pci.bar>EXO_XHCI_BAR_SIZE-width)return -1;
    unsigned off=(unsigned)(addr-x->pci.bar);
    return write?exo_xhci_write(x,off,*value):exo_xhci_read(x,off,value);
}
#endif
