/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_AHCI_DUAL_H
#define EXO_AHCI_DUAL_H
#include "ahci_mmio.h"
#include "ahci_atapi.h"
/* Two synchronous ports, one slot each. No hotplug, NCQ or hardware DMA.
 * Guest execution and mappings must remain frozen during each access.
 * Both ports share a caller-owned nonaliasing bounce buffer. */
struct exo_hba_dual {
    struct exo_hba disk,optical;
    struct exo_scsi_sense sense;
};
static inline int exo_dual_init(struct exo_hba_dual *h,const struct exo_gmem *m,
    const struct exo_media_bus *b,void *bounce,size_t capacity)
{
    if(!h||capacity<2048)return -1;
    struct exo_hba_dual q={0};
    if(exo_hba_init(&q.disk,m,b,bounce,capacity)||
       exo_hba_init(&q.optical,m,b,bounce,capacity))return -1;
    q.optical.tfd=0x50; /* drive exists even without media */
    *h=q;return 0;
}
static inline unsigned exo_dual_irq(const struct exo_hba_dual *h,const struct exo_pci_ahci *p)
{
    return h&&p&&(h->disk.ghc&EXO_HBA_IE)&&!(p->command&0x400)&&
        ((h->disk.pis&h->disk.pie)||(h->optical.pis&h->optical.pie));
}
/* Protect other port's active metadata. Shared guest data buffers are
 * allowed between completed commands, not aliases of active metadata. */
static inline int exo_dual_other_alias(const struct exo_hba *other,uint64_t a,size_t n)
{
    return ((other->cmd&EXO_PX_ST)&&exo_ahci_overlap(a,n,other->clb,1024))||
        ((other->cmd&EXO_PX_FRE)&&exo_ahci_overlap(a,n,other->fb,256));
}
static inline int exo_dual_check_other(const struct exo_hba *p,const struct exo_hba *o,
    uint64_t table,unsigned count,const struct exo_ahci_prd *prd)
{
    if(exo_dual_other_alias(o,p->clb,1024)||exo_dual_other_alias(o,p->fb,256)||
       exo_dual_other_alias(o,table,128u+16u*count))return -1;
    for(unsigned i=0;i<count;i++)
        if(exo_dual_other_alias(o,prd[i].addr,prd[i].bytes))return -1;
    return 0;
}
static inline void exo_dual_issue(struct exo_hba_dual *h,unsigned optical,
    const struct exo_pci_ahci *pci)
{
    struct exo_hba *p=optical?&h->optical:&h->disk;
    const struct exo_hba *o=optical?&h->disk:&h->optical;
    if(!(pci->command&4)||(p->cmd&17)!=17)goto bad;
    if(!optical){
        struct exo_ahci_plan q;
        unsigned char header[32];
        if(exo_hba_preflight(p,&q)||exo_gmem_read(p->mem,p->clb,header,32)||
           exo_dual_check_other(p,o,exo_ahci_le64(header+8),q.count,q.prd))goto bad;
        exo_hba_issue(p,pci);return;
    }
    struct exo_atapi_plan q;
    if(p->clb%1024||p->fb%256||
       exo_gmem_span(p->mem,p->clb,1024,EXO_GMEM_READ)||
       exo_gmem_span(p->mem,p->fb,256,EXO_GMEM_WRITE)||
       exo_ahci_overlap(p->clb,1024,p->fb,256)||
       exo_atapi_plan_read(p->mem,p->clb,&q)||q.bytes>p->capacity||
       exo_ahci_overlap(q.table,128u+16u*q.count,p->clb,1024)||
       exo_ahci_overlap(q.table,128u+16u*q.count,p->fb,256)||
       exo_dual_check_other(p,o,q.table,q.count,q.prd))goto bad;
    for(unsigned i=0;i<q.count;i++)
        if(exo_ahci_overlap(q.prd[i].addr,q.prd[i].bytes,p->clb,1024)||
           exo_ahci_overlap(q.prd[i].addr,q.prd[i].bytes,p->fb,256))goto bad;
    unsigned char status[20];size_t used;
    int rc=exo_atapi_command(p->mem,p->media,&h->sense,p->clb,p->bounce,p->capacity,status,&used);
    if(exo_gmem_write(p->mem,p->fb+0x40,status,20))goto bad;
    p->tfd=status[2]|((uint32_t)status[3]<<8);p->pis|=EXO_PX_DHRS;
    if(rc)p->pis|=EXO_PX_TFES;
    else if(used&&q.ioc)p->pis|=EXO_PX_DPS;
    return;
bad:
    p->pis|=EXO_PX_HBFS;p->tfd=0x451;
}
static inline int exo_dual_mmio(struct exo_hba_dual *h,const struct exo_pci_ahci *pci,
    uint64_t addr,unsigned width,int write,uint32_t *v)
{
    uint32_t off;
    if(!h||!v||exo_pci_mmio_offset(pci,addr,width,&off))return -1;
    if(off<0x100){
        if(write&&off==4&&(*v&1)){
            exo_hba_reset(&h->disk);exo_hba_reset(&h->optical);
            h->optical.tfd=0x50;h->sense=(struct exo_scsi_sense){0};return 0;
        }
        if(!write){
            if(off==0){*v=0x80100001u;return 0;}
            if(off==8){*v=(uint32_t)!!(h->disk.pis&h->disk.pie)|
                          ((uint32_t)!!(h->optical.pis&h->optical.pie)<<1);return 0;}
            if(off==12){*v=3;return 0;}
        }
        return write?exo_hba_write(&h->disk,pci,off,*v):exo_hba_read(&h->disk,off,v);
    }
    if(off>=0x200){if(!write)*v=0;return 0;}
    unsigned optical=off>=0x180;
    struct exo_hba *p=optical?&h->optical:&h->disk;
    if(optical)off-=0x80;
    if(write&&off==0x138){
        if(*v&~1u){p->pis|=EXO_PX_HBFS;return 0;}
        if(*v&1)exo_dual_issue(h,optical,pci);
        return 0;
    }
    if(optical&&!write){
        if(off==0x124){*v=0xeb140101u;return 0;}
        if(off==0x128){*v=0x113u;return 0;}
    }
    return write?exo_hba_write(p,pci,off,*v):exo_hba_read(p,off,v);
}
#endif
