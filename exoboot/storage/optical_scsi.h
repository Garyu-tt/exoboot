/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_OPTICAL_SCSI_H
#define EXO_OPTICAL_SCSI_H
#include "../core/virtual_media.h"
#include <string.h>
/* Read-only optical SCSI command subset, not ATAPI packet transport.
 * One initiator, caller serializes requests and owns bounce buffers.
 * No direct guest pointers, hotplug or asynchronous commands. */
enum exo_scsi_status { EXO_SCSI_GOOD=0, EXO_SCSI_CHECK=2 };
struct exo_scsi_sense { unsigned char key,asc,ascq; };
static inline int exo_scsi_error(struct exo_scsi_sense *s,unsigned char key,unsigned char asc)
{*s=(struct exo_scsi_sense){key,asc,0};return EXO_SCSI_CHECK;}
static inline uint32_t exo_scsi_be32(const unsigned char *p)
{return ((uint32_t)p[0]<<24)|((uint32_t)p[1]<<16)|((uint32_t)p[2]<<8)|p[3];}
static inline void exo_scsi_put32(unsigned char *p,uint32_t v)
{for(unsigned i=0;i<4;i++)p[3-i]=(unsigned char)(v>>(8*i));}
static inline int exo_scsi_response(const unsigned char *p,size_t n,unsigned allocation,
    void *buf,size_t cap,size_t *used)
{
    if(n>allocation)n=allocation;
    if(n>cap||(!buf&&n))return -1;
    if(n)memcpy(buf,p,n);
    *used=n;return 0;
}
/* Implements TUR, REQUEST SENSE, standard INQUIRY, READ CAPACITY(10),
 * READ(10/12). Others report illegal request, including writes. Sense
 * persists until REQUEST SENSE successfully completes. */
static inline int exo_optical_execute(const struct exo_media_bus *bus,
    struct exo_scsi_sense *sense,const unsigned char *cdb,size_t cdb_len,
    void *buf,size_t cap,size_t *used)
{
    if(!sense||!used)return EXO_SCSI_CHECK;
    *used=0;
    if(!cdb||!cdb_len)return exo_scsi_error(sense,5,0x24);
    unsigned op=cdb[0];
    size_t expected=op==0xa8?12:(op==0x25||op==0x28)?10:6;
    if(cdb_len!=expected&&!(expected==6&&cdb_len==12)&&
       !(expected==10&&cdb_len==12))return exo_scsi_error(sense,5,0x24);
    for(size_t i=expected;i<cdb_len;i++)
        if(cdb[i])return exo_scsi_error(sense,5,0x24);
    if(cdb[expected-1])return exo_scsi_error(sense,5,0x24);
    if(op==0x03||op==0x12){
        if(cdb[1]||cdb[2]||cdb[3])return exo_scsi_error(sense,5,0x24);
        unsigned char reply[36]={0};
        size_t n;
        if(op==0x03){
            reply[0]=0x70;reply[2]=sense->key;reply[7]=10;
            reply[12]=sense->asc;reply[13]=sense->ascq;n=18;
        }else{
            reply[0]=5;reply[1]=0x80;reply[2]=5;reply[3]=2;reply[4]=31;
            memcpy(reply+8,"EXOBOOT ",8);
            memcpy(reply+16,"Virtual CD-ROM  ",16);
            memcpy(reply+32,"R012",4);n=36;
        }
        if(exo_scsi_response(reply,n,cdb[4],buf,cap,used))
            return exo_scsi_error(sense,5,0x24);
        if(op==0x03)*sense=(struct exo_scsi_sense){0};
        return EXO_SCSI_GOOD;
    }
    if(op!=0&&op!=0x25&&op!=0x28&&op!=0xa8)return exo_scsi_error(sense,5,0x20);
    struct exo_media_geometry g;
    if(exo_media_geometry(bus,EXO_MEDIA_OPTICAL,&g))return exo_scsi_error(sense,2,0x3a);
    if(g.sector_size!=2048||!g.readonly)return exo_scsi_error(sense,4,0x44);
    if(op==0){
        if(cdb[1]||cdb[2]||cdb[3]||cdb[4])return exo_scsi_error(sense,5,0x24);
        return EXO_SCSI_GOOD;
    }
    if(op==0x25){
        for(unsigned i=1;i<9;i++)if(cdb[i])return exo_scsi_error(sense,5,0x24);
        unsigned char reply[8];
        uint64_t last=g.sectors-1;
        exo_scsi_put32(reply,last>UINT32_MAX?UINT32_MAX:(uint32_t)last);
        exo_scsi_put32(reply+4,2048);
        if(exo_scsi_response(reply,8,8,buf,cap,used))return exo_scsi_error(sense,5,0x24);
        return EXO_SCSI_GOOD;
    }
    if(cdb[1]||(op==0x28?cdb[6]:cdb[10]))return exo_scsi_error(sense,5,0x24);
    uint32_t lba=exo_scsi_be32(cdb+2);
    uint32_t count=op==0x28?((uint32_t)cdb[7]<<8)|cdb[8]:exo_scsi_be32(cdb+6);
    if(!count)return EXO_SCSI_GOOD;
    if(lba>=g.sectors||count>g.sectors-lba)return exo_scsi_error(sense,5,0x21);
    if(!buf||count>cap/2048)return exo_scsi_error(sense,5,0x24);
    if(exo_media_io(bus,EXO_MEDIA_OPTICAL,EXO_MEDIA_READ,lba,count,buf,cap))
        return exo_scsi_error(sense,3,0x11);
    *used=(size_t)count*2048;return EXO_SCSI_GOOD;
}
#endif
