/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_SATA_FIS_H
#define EXO_SATA_FIS_H
#include "ata_media.h"
#define EXO_FIS_REG_H2D 0x27u
#define EXO_FIS_REG_D2H 0x34u
#define EXO_FIS_REG_SIZE 20u
#define EXO_SATA_MAX_BYTES (1024u*1024u)
enum exo_sata_direction { EXO_SATA_NONE, EXO_SATA_IN, EXO_SATA_OUT };
struct exo_sata_request {
    unsigned command;
    uint64_t lba;
    uint32_t count;
    size_t bytes;
    enum exo_sata_direction direction;
};
/* Decode a conservative single-port ATA Register H2D FIS subset.
 * No NCQ, DMA commands, resets, ATAPI or port multiplier.
 * IDENTIFY and flush ignore taskfile address/count. Nonzero reserved
 * fields and unsupported features are rejected before backend access. */
static inline int exo_sata_decode(const unsigned char *p,size_t n,
    struct exo_sata_request *out)
{
    if(!p||!out||n!=EXO_FIS_REG_SIZE||p[0]!=EXO_FIS_REG_H2D||
       p[1]!=0x80||p[3]||p[11]||p[14]||p[15]||p[16]||p[17]||p[18]||p[19])
        return EXO_ATA_ABRT;
    struct exo_sata_request q={0};
    q.command=p[2];
    if(q.command==EXO_ATA_ID){q.bytes=512;q.direction=EXO_SATA_IN;}
    else if(q.command==EXO_ATA_FLUSH||q.command==EXO_ATA_FLUSH_EXT){}
    else{
        int ext=q.command==EXO_ATA_READ_EXT||q.command==EXO_ATA_WRITE_EXT;
        int write=q.command==EXO_ATA_WRITE||q.command==EXO_ATA_WRITE_EXT;
        if(!ext&&q.command!=EXO_ATA_READ&&q.command!=EXO_ATA_WRITE)return EXO_ATA_ABRT;
        if(!(p[7]&0x40)||(p[7]&0x10))return EXO_ATA_ABRT;
        q.lba=(uint64_t)p[4]|((uint64_t)p[5]<<8)|((uint64_t)p[6]<<16);
        q.count=p[12];
        if(ext){
            if(p[7]&15)return EXO_ATA_ABRT;
            q.lba|=((uint64_t)p[8]<<24)|((uint64_t)p[9]<<32)|((uint64_t)p[10]<<40);
            q.count|=(uint32_t)p[13]<<8;
        }else{
            if(p[8]||p[9]||p[10]||p[13])return EXO_ATA_ABRT;
            q.lba|=(uint64_t)(p[7]&15)<<24;
        }
        uint32_t count=q.count?q.count:(ext?65536u:256u);
        if(count>EXO_SATA_MAX_BYTES/512)return EXO_ATA_ABRT;
        q.bytes=(size_t)count*512;
        q.direction=write?EXO_SATA_OUT:EXO_SATA_IN;
    }
    *out=q;return EXO_ATA_OK;
}
/* Minimal status FIS. No device-register residual semantics; no interrupt
 * is actually delivered here. Error is an ATA error bitmask. */
static inline void exo_sata_status(unsigned char p[20],unsigned error)
{
    memset(p,0,20);p[0]=EXO_FIS_REG_D2H;
    p[1]=0x40;p[2]=error?0x51:0x50;p[3]=(unsigned char)error;
}
/* Trusted, already staged bounce data only. Input length must match the
 * command, output capacity must accommodate the entire result. */
static inline int exo_sata_execute(const struct exo_media_bus *bus,
    const unsigned char *fis,size_t fis_size,void *buf,size_t capacity,
    enum exo_sata_direction direction,size_t *used,unsigned char status[20])
{
    if(!used||!status)return EXO_ATA_ABRT;
    *used=0;
    struct exo_sata_request q;
    int rc=exo_sata_decode(fis,fis_size,&q);
    if(!rc&&(direction!=q.direction||capacity<q.bytes||
        (q.bytes&&!buf)||(!q.bytes&&(buf||capacity))||
        (q.direction==EXO_SATA_OUT&&capacity!=q.bytes)))rc=EXO_ATA_ABRT;
    if(!rc)rc=exo_ata_execute(bus,q.command,q.lba,q.count,buf,q.bytes);
    if(!rc)*used=q.bytes;
    exo_sata_status(status,(unsigned)rc);return rc;
}
#endif
