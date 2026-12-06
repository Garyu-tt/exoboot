/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_AHCI_COMMAND_H
#define EXO_AHCI_COMMAND_H
#include "../core/guest_memory.h"
#include "sata_fis.h"
#define EXO_AHCI_MAX_PRD 64u
#define EXO_AHCI_HEADER_SIZE 32u
#define EXO_AHCI_TABLE_PREFIX 128u
struct exo_ahci_prd { uint64_t addr; size_t bytes; };
struct exo_ahci_plan {
    unsigned char fis[20];
    struct exo_sata_request request;
    struct exo_ahci_prd prd[EXO_AHCI_MAX_PRD];
    unsigned count, ioc;
};
static inline uint32_t exo_ahci_le32(const unsigned char *p)
{return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static inline uint64_t exo_ahci_le64(const unsigned char *p)
{return exo_ahci_le32(p)|((uint64_t)exo_ahci_le32(p+4)<<32);}
static inline void exo_ahci_put32(unsigned char *p,uint32_t v)
{for(unsigned i=0;i<4;i++)p[i]=(unsigned char)(v>>(8*i));}
static inline int exo_ahci_overlap(uint64_t a,size_t n,uint64_t b,size_t m)
{return a<=b ? b-a<n : a-b<m;}
/* Decode one guest-owned command header and table into an immutable plan.
 * Caller serializes guest execution and retains a stable RAM map. Only
 * single-port, non-NCQ, non-ATAPI commands; no hardware DMA. Exact PRDT
 * byte count and nonoverlapping descriptors are conservative R14 limits.
 * Standard READ/WRITE DMA opcodes map to the synchronous ATA backend. */
static inline int exo_ahci_plan_read(const struct exo_gmem *mem,uint64_t header,
    struct exo_ahci_plan *out)
{
    unsigned char h[32],d[16];
    struct exo_ahci_plan q={0};
    if(!out||header%32||exo_gmem_read(mem,header,h,sizeof h)||
       exo_gmem_span(mem,header+4,4,EXO_GMEM_WRITE))return -1;
    uint32_t flags=exo_ahci_le32(h),low=flags&0xffff;
    unsigned count=flags>>16;
    uint64_t table=exo_ahci_le64(h+8);
    if((low&31)!=5||(low&~0x45u)||count>EXO_AHCI_MAX_PRD||table%128)return -1;
    for(unsigned i=16;i<32;i++)if(h[i])return -1;
    size_t table_bytes=EXO_AHCI_TABLE_PREFIX+16u*count;
    if(exo_gmem_span(mem,table,table_bytes,EXO_GMEM_READ)||
       exo_ahci_overlap(header,32,table,table_bytes)||
       exo_gmem_read(mem,table,q.fis,sizeof q.fis))return -1;
    switch(q.fis[2]){
    case 0xc8:q.fis[2]=EXO_ATA_READ;break;
    case 0xca:q.fis[2]=EXO_ATA_WRITE;break;
    case 0x25:q.fis[2]=EXO_ATA_READ_EXT;break;
    case 0x35:q.fis[2]=EXO_ATA_WRITE_EXT;break;
    default:break;
    }
    if(exo_sata_decode(q.fis,sizeof q.fis,&q.request)||
       (!!(low&64)!=(q.request.direction==EXO_SATA_OUT))||
       (!!count!=!!q.request.bytes))return -1;
    unsigned perm=q.request.direction==EXO_SATA_IN?EXO_GMEM_WRITE:EXO_GMEM_READ;
    size_t total=0;
    for(unsigned i=0;i<count;i++){
        if(exo_gmem_read(mem,table+128u+16u*i,d,sizeof d))return -1;
        uint64_t addr=exo_ahci_le64(d);
        uint32_t f=exo_ahci_le32(d+12);
        size_t n=(f&0x3fffffu)+1u;
        if(exo_ahci_le32(d+8)||(f&0x7fc00000u)||(addr&1)||(n&1)||
           n>q.request.bytes-total||exo_gmem_span(mem,addr,n,perm)||
           exo_ahci_overlap(addr,n,header,32)||
           exo_ahci_overlap(addr,n,table,table_bytes))return -1;
        for(unsigned j=0;j<i;j++)
            if(exo_ahci_overlap(addr,n,q.prd[j].addr,q.prd[j].bytes))return -1;
        q.prd[i]=(struct exo_ahci_prd){addr,n};
        q.ioc|=f>>31;total+=n;
    }
    if(total!=q.request.bytes)return -1;
    q.count=count;*out=q;return 0;
}
/* Preflight all descriptors and capacity before any media I/O. Caller
 * owns nonaliasing trusted bounce buffer and serialized guest RAM.
 * PRDBC is set to zero before execution and actual bytes after success.
 * On failure status is returned out-of-band; no received-FIS area or IRQ.
 * Backend write failure can partially modify the disk. */
static inline int exo_ahci_command(const struct exo_gmem *mem,
    const struct exo_media_bus *bus,uint64_t header,void *bounce,size_t capacity,
    unsigned char status[20],size_t *used)
{
    if(!status||!used)return -1;
    *used=0;exo_sata_status(status,EXO_ATA_ABRT);
    struct exo_ahci_plan q;
    if(exo_ahci_plan_read(mem,header,&q)||q.request.bytes>capacity||
       (q.request.bytes&&!bounce))return -1;
    unsigned char bytes[4]={0};
    if(exo_gmem_write(mem,header+4,bytes,4))return -1;
    unsigned char *p=bounce;
    size_t offset=0;
    if(q.request.direction==EXO_SATA_OUT){
        for(unsigned i=0;i<q.count;i++){
            if(exo_gmem_read(mem,q.prd[i].addr,p+offset,q.prd[i].bytes))return -1;
            offset+=q.prd[i].bytes;
        }
    }
    size_t actual=0;
    int rc=exo_sata_execute(bus,q.fis,sizeof q.fis,q.request.bytes?bounce:NULL,
        q.request.bytes,q.request.direction,&actual,status);
    if(rc)return rc;
    if(actual!=q.request.bytes){exo_sata_status(status,EXO_ATA_ABRT);return -1;}
    offset=0;
    if(q.request.direction==EXO_SATA_IN){
        for(unsigned i=0;i<q.count;i++){
            if(exo_gmem_write(mem,q.prd[i].addr,p+offset,q.prd[i].bytes)){
                exo_sata_status(status,EXO_ATA_ABRT);return -1;
            }
            offset+=q.prd[i].bytes;
        }
    }
    exo_ahci_put32(bytes,(uint32_t)actual);
    if(exo_gmem_write(mem,header+4,bytes,4)){exo_sata_status(status,EXO_ATA_ABRT);return -1;}
    *used=actual;return 0;
}
#endif
