/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_AHCI_MMIO_H
#define EXO_AHCI_MMIO_H
#include "ahci_command.h"
#include "../core/pci_config.h"
/* Experimental single SATA port, one synchronous command slot.
 * Caller serializes vCPUs and all accesses, owns immutable RAM mappings
 * and nonaliasing bounce buffer. No PCI bus registration or hardware DMA. */
#define EXO_HBA_AE (UINT32_C(1)<<31)
#define EXO_HBA_IE 2u
#define EXO_PX_ST 1u
#define EXO_PX_FRE 16u
#define EXO_PX_FR (1u<<14)
#define EXO_PX_CR (1u<<15)
#define EXO_PX_DHRS 1u
#define EXO_PX_DPS (1u<<5)
#define EXO_PX_HBFS (1u<<29)
#define EXO_PX_TFES (1u<<30)
#define EXO_PX_EVENTS (EXO_PX_DHRS|EXO_PX_DPS|EXO_PX_HBFS|EXO_PX_TFES)
struct exo_hba {
    uint64_t clb,fb;
    uint32_t ghc,pis,pie,cmd,tfd,serr;
    const struct exo_gmem *mem;
    const struct exo_media_bus *media;
    void *bounce;
    size_t capacity;
};
static inline int exo_hba_present(const struct exo_hba *h)
{
    struct exo_media_geometry g;
    return h&&!exo_media_geometry(h->media,EXO_MEDIA_SYSTEM,&g)&&
        g.sector_size==512&&g.sectors<EXO_ATA_MAX_SECTORS;
}
static inline void exo_hba_reset(struct exo_hba *h)
{
    h->clb=h->fb=0;
    h->ghc=EXO_HBA_AE;h->pis=h->pie=h->cmd=h->serr=0;
    h->tfd=exo_hba_present(h)?0x50:0x7f;
}
static inline int exo_hba_init(struct exo_hba *h,const struct exo_gmem *m,
    const struct exo_media_bus *b,void *bounce,size_t capacity)
{
    if(!h||!exo_gmem_valid(m)||!b||!bounce||capacity<512)return -1;
    *h=(struct exo_hba){.mem=m,.media=b,.bounce=bounce,.capacity=capacity};
    exo_hba_reset(h);return 0;
}
static inline unsigned exo_hba_irq(const struct exo_hba *h,const struct exo_pci_ahci *pci)
{
    return h&&pci&&(h->ghc&EXO_HBA_IE)&&!(pci->command&0x400)&&
        (h->pis&h->pie);
}
/* Reject aliases with the entire command list or received FIS page,
 * not merely the active header. No media access before preflight. */
static inline int exo_hba_preflight(struct exo_hba *h,struct exo_ahci_plan *plan)
{
    unsigned char header[32];
    if(h->clb%1024||h->fb%256||
       exo_gmem_span(h->mem,h->clb,1024,EXO_GMEM_READ)||
       exo_gmem_span(h->mem,h->fb,256,EXO_GMEM_WRITE)||
       exo_ahci_overlap(h->clb,1024,h->fb,256)||
       exo_gmem_read(h->mem,h->clb,header,sizeof header)||
       exo_ahci_plan_read(h->mem,h->clb,plan)||
       plan->request.bytes>h->capacity)return -1;
    uint64_t table=exo_ahci_le64(header+8);
    size_t n=128u+16u*plan->count;
    if(exo_ahci_overlap(table,n,h->clb,1024)||exo_ahci_overlap(table,n,h->fb,256))return -1;
    for(unsigned i=0;i<plan->count;i++)
        if(exo_ahci_overlap(plan->prd[i].addr,plan->prd[i].bytes,h->clb,1024)||
           exo_ahci_overlap(plan->prd[i].addr,plan->prd[i].bytes,h->fb,256))return -1;
    return 0;
}
static inline void exo_hba_issue(struct exo_hba *h,const struct exo_pci_ahci *pci)
{
    struct exo_ahci_plan plan;
    if(!(pci->command&4)||(h->cmd&(EXO_PX_ST|EXO_PX_FRE))!=(EXO_PX_ST|EXO_PX_FRE)||
       !exo_hba_present(h)||exo_hba_preflight(h,&plan)){
        h->pis|=EXO_PX_HBFS;h->tfd=0x451;return;
    }
    unsigned char status[20];size_t used;
    int rc=exo_ahci_command(h->mem,h->media,h->clb,h->bounce,h->capacity,status,&used);
    if(exo_gmem_write(h->mem,h->fb+0x40,status,sizeof status)){
        h->pis|=EXO_PX_HBFS;h->tfd=0x451;return;
    }
    h->tfd=(uint32_t)status[2]|((uint32_t)status[3]<<8);
    h->pis|=EXO_PX_DHRS;
    if(rc)h->pis|=EXO_PX_TFES;
    else if(used&&plan.ioc)h->pis|=EXO_PX_DPS;
}
static inline int exo_hba_read(const struct exo_hba *h,unsigned off,uint32_t *out)
{
    if(!h||!out||off%4||off>=4096)return -1;
    uint32_t v=0;
    switch(off){
    case 0x00:v=0x80100000u;break; /* 64-bit addresses, Gen1, one slot/port */
    case 0x04:v=h->ghc;break;
    case 0x08:v=!!(h->pis&h->pie);break;
    case 0x0c:v=1;break;
    case 0x10:v=0x00010000u;break;
    case 0x100:v=(uint32_t)h->clb;break;
    case 0x104:v=(uint32_t)(h->clb>>32);break;
    case 0x108:v=(uint32_t)h->fb;break;
    case 0x10c:v=(uint32_t)(h->fb>>32);break;
    case 0x110:v=h->pis;break;
    case 0x114:v=h->pie;break;
    case 0x118:v=h->cmd|((h->cmd&EXO_PX_ST)?EXO_PX_CR:0)|
        ((h->cmd&EXO_PX_FRE)?EXO_PX_FR:0);break;
    case 0x120:v=h->tfd;break;
    case 0x124:v=exo_hba_present(h)?0x00000101u:UINT32_MAX;break;
    case 0x128:v=exo_hba_present(h)?0x113u:0;break;
    case 0x130:v=h->serr;break;
    /* PxCI always zero after synchronous completion. */
    default:break;
    }
    *out=v;return 0;
}
static inline int exo_hba_write(struct exo_hba *h,const struct exo_pci_ahci *pci,
    unsigned off,uint32_t v)
{
    if(!h||!pci||off%4||off>=4096)return -1;
    switch(off){
    case 0x04:if(v&1)exo_hba_reset(h);else h->ghc=EXO_HBA_AE|(v&EXO_HBA_IE);break;
    case 0x08:break; /* global summary derived from port IS & IE */
    case 0x100:if(h->cmd&EXO_PX_ST)return -1;
        h->clb=(h->clb&UINT64_C(0xffffffff00000000))|(v&~1023u);break;
    case 0x104:if(h->cmd&EXO_PX_ST)return -1;
        h->clb=(h->clb&UINT64_C(0xffffffff))|((uint64_t)v<<32);break;
    case 0x108:if(h->cmd&EXO_PX_FRE)return -1;
        h->fb=(h->fb&UINT64_C(0xffffffff00000000))|(v&~255u);break;
    case 0x10c:if(h->cmd&EXO_PX_FRE)return -1;
        h->fb=(h->fb&UINT64_C(0xffffffff))|((uint64_t)v<<32);break;
    case 0x110:h->pis&=~v;break;
    case 0x114:h->pie=v&EXO_PX_EVENTS;break;
    case 0x118:h->cmd=v&(EXO_PX_ST|EXO_PX_FRE);break;
    case 0x130:h->serr&=~v;break;
    case 0x138:/* Accepted MMIO transaction, device reports error via port status. */
        if(v&~1u){h->pis|=EXO_PX_HBFS;return 0;}
        if(v&1)exo_hba_issue(h,pci);
        break;
    default:break;
    }
    return 0;
}
/* Guest-visible BAR accesses must pass PCI memory-space gating first.
 * The runtime separately ensures BAR allocation does not overlap RAM. */
static inline int exo_hba_mmio(struct exo_hba *h,const struct exo_pci_ahci *pci,
    uint64_t addr,unsigned width,int write,uint32_t *value)
{
    uint32_t off;
    if(!value||exo_pci_mmio_offset(pci,addr,width,&off))return -1;
    return write?exo_hba_write(h,pci,off,*value):exo_hba_read(h,off,value);
}
#endif
