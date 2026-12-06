/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_AHCI_ATAPI_H
#define EXO_AHCI_ATAPI_H
#include "ahci_command.h"
#include "optical_scsi.h"
/* Single serialized optical target. No hardware DMA or guest pointer
 * dereference. Caller owns stable mappings and disjoint bounce storage.
 * PACKET supports DMA data-in and no-data commands only. */
struct exo_atapi_plan {
    struct exo_ahci_prd prd[EXO_AHCI_MAX_PRD];
    unsigned char cdb[12];
    uint64_t table;
    size_t bytes;
    unsigned count,ioc,identify;
};
static inline int exo_atapi_plan_read(const struct exo_gmem *mem,uint64_t header,
    struct exo_atapi_plan *out)
{
    unsigned char h[32],fis[20],d[16];
    struct exo_atapi_plan q={0};
    if(!out||header%32||exo_gmem_read(mem,header,h,32)||
       exo_gmem_span(mem,header+4,4,EXO_GMEM_WRITE))return -1;
    uint32_t f=exo_ahci_le32(h);
    unsigned low=f&0xffff,count=f>>16;
    q.table=exo_ahci_le64(h+8);
    if((low!=5&&low!=0x25)||count>EXO_AHCI_MAX_PRD||q.table%128)return -1;
    for(unsigned i=16;i<32;i++)if(h[i])return -1;
    size_t tbytes=128u+16u*count;
    if(exo_gmem_span(mem,q.table,tbytes,EXO_GMEM_READ)||
       exo_ahci_overlap(header,32,q.table,tbytes)||
       exo_gmem_read(mem,q.table,fis,20))return -1;
    if(fis[0]!=0x27||fis[1]!=0x80)return -1;
    for(unsigned i=8;i<20;i++)if(fis[i])return -1;
    if(fis[2]==0xa1&&low==5){
        if(fis[3])return -1;
        q.identify=1;q.bytes=512;
    }else if(fis[2]==0xa0&&low==0x25){
        if(fis[3]!=1||exo_gmem_read(mem,q.table+64,q.cdb,12))return -1;
        switch(q.cdb[0]){
        case 0:break;
        case 3:q.bytes=q.cdb[4]<18?q.cdb[4]:18;break;
        case 0x12:q.bytes=q.cdb[4]<36?q.cdb[4]:36;break;
        case 0x25:q.bytes=8;break;
        case 0x28:case 0xa8:{
            uint32_t n=q.cdb[0]==0x28?((uint32_t)q.cdb[7]<<8)|q.cdb[8]:exo_scsi_be32(q.cdb+6);
            if(n>EXO_SATA_MAX_BYTES/2048)return -1;
            q.bytes=(size_t)n*2048;break;
        }
        default:break; /* unsupported packet returns SCSI illegal request */
        }
    }else return -1;
    if(!!count!=!!q.bytes)return -1;
    size_t total=0;
    for(unsigned i=0;i<count;i++){
        if(exo_gmem_read(mem,q.table+128u+16u*i,d,16))return -1;
        uint64_t addr=exo_ahci_le64(d);uint32_t flags=exo_ahci_le32(d+12);
        size_t n=(flags&0x3fffffu)+1u;
        if(exo_ahci_le32(d+8)||(flags&0x7fc00000u)||(addr&1)||(n&1)||
           n>EXO_SATA_MAX_BYTES-total||exo_gmem_span(mem,addr,n,EXO_GMEM_WRITE)||
           exo_ahci_overlap(addr,n,header,32)||exo_ahci_overlap(addr,n,q.table,tbytes))return -1;
        for(unsigned j=0;j<i;j++)
            if(exo_ahci_overlap(addr,n,q.prd[j].addr,q.prd[j].bytes))return -1;
        q.prd[i]=(struct exo_ahci_prd){addr,n};total+=n;q.ioc|=flags>>31;
    }
    if(total<q.bytes)return -1;
    q.count=count;*out=q;return 0;
}
static inline void exo_atapi_identify(unsigned char *p)
{
    memset(p,0,512);
    exo_ata_word(p,0,0x8580); /* packet device, CD-ROM, removable, 12-byte packet */
    exo_ata_text(p,10,10,"EXOBOOT-CDROM");
    exo_ata_text(p,23,4,"R16");
    exo_ata_text(p,27,20,"Exoboot Virtual CD-ROM");
    exo_ata_word(p,49,1u<<8); /* DMA packet transfers */
    exo_ata_word(p,80,1u<<6);
    p[510]=0xa5;unsigned sum=0;
    for(unsigned i=0;i<511;i++)sum+=p[i];
    p[511]=(unsigned char)(0u-sum);
}
/* PRDBC records actual response length, including short INQUIRY/sense.
 * Malformed descriptors fail before backend I/O. No received FIS here. */
static inline int exo_atapi_command(const struct exo_gmem *mem,
    const struct exo_media_bus *bus,struct exo_scsi_sense *sense,uint64_t header,
    void *bounce,size_t capacity,unsigned char status[20],size_t *used)
{
    if(!status||!used)return -1;
    *used=0;exo_sata_status(status,EXO_ATA_ABRT);
    struct exo_atapi_plan q;
    if(!sense||exo_atapi_plan_read(mem,header,&q)||q.bytes>capacity||
       (q.bytes&&!bounce))return -1;
    unsigned char prdbc[4]={0};
    if(exo_gmem_write(mem,header+4,prdbc,4))return -1;
    size_t actual=0;
    if(q.identify){exo_atapi_identify(bounce);actual=512;}
    else if(exo_optical_execute(bus,sense,q.cdb,12,bounce,q.bytes,&actual)){
        unsigned error=((unsigned)sense->key<<4)|EXO_ATA_ABRT;
        exo_sata_status(status,error);return (int)error;
    }
    if(actual>q.bytes)return -1;
    size_t off=0;
    for(unsigned i=0;i<q.count&&off<actual;i++){
        size_t n=q.prd[i].bytes;
        if(n>actual-off)n=actual-off;
        if(exo_gmem_write(mem,q.prd[i].addr,(unsigned char *)bounce+off,n))return -1;
        off+=n;
    }
    if(off!=actual)return -1;
    exo_ahci_put32(prdbc,(uint32_t)actual);
    if(exo_gmem_write(mem,header+4,prdbc,4))return -1;
    exo_sata_status(status,0);*used=actual;return 0;
}
#endif
