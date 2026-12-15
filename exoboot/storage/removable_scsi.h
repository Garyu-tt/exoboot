/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_REMOVABLE_SCSI_H
#define EXO_REMOVABLE_SCSI_H
#include "../core/removable_media.h"
#include "optical_scsi.h"

/* Direct-access removable disk command layer. The future transport owns
 * direction, buffer lifetime, BOT state, DMA and enumeration. Synchronous
 * requests from one serialized initiator; no direct guest pointers. */
enum exo_rs_direction { EXO_RS_NONE, EXO_RS_IN, EXO_RS_OUT };
struct exo_rs_target {
    unsigned slot;
    uint64_t generation;
    struct exo_scsi_sense sense;
};
static inline int exo_rs_error(struct exo_rs_target *t,unsigned char key,unsigned char asc)
{return exo_scsi_error(&t->sense,key,asc);}
static inline int exo_rs_execute(const struct exo_rm_manager *m,
    struct exo_rs_target *t,const unsigned char *cdb,size_t len,
    enum exo_rs_direction dir,void *buf,size_t cap,size_t *used)
{
    if(!used)return EXO_SCSI_CHECK;
    *used=0;
    if(!t)return EXO_SCSI_CHECK;
    if(!cdb||!len||t->slot>=EXO_RM_ISO)return exo_rs_error(t,5,0x24);
    unsigned op=cdb[0];
    size_t expected;
    enum exo_rs_direction want;
    switch(op){
    case 0x00: expected=6;want=EXO_RS_NONE;break;
    case 0x03:case 0x12:case 0x1a:expected=6;want=EXO_RS_IN;break;
    case 0x25:case 0x28:expected=10;want=EXO_RS_IN;break;
    case 0x2a:expected=10;want=EXO_RS_OUT;break;
    case 0x35:expected=10;want=EXO_RS_NONE;break;
    default:return exo_rs_error(t,5,0x20);
    }
    if(len!=expected||dir!=want||cdb[len-1]||
       (dir==EXO_RS_NONE&&(cap||buf)))
        return exo_rs_error(t,5,0x24);
    if(op==0x03||op==0x12){
        if(cdb[1]||cdb[2]||cdb[3])return exo_rs_error(t,5,0x24);
        unsigned char response[36]={0};
        size_t n=36;
        if(op==0x03){
            response[0]=0x70;response[2]=t->sense.key;response[7]=10;
            response[12]=t->sense.asc;response[13]=t->sense.ascq;n=18;
        }else{
            response[0]=0;response[1]=0x80;response[2]=5;response[3]=2;
            response[4]=31;
            memcpy(response+8,"EXOBOOT ",8);
            memcpy(response+16,"Virtual USB Disk",16);
            memcpy(response+32,"R003",4);
        }
        if(exo_scsi_response(response,n,cdb[4],buf,cap,used))
            return exo_rs_error(t,5,0x24);
        if(op==0x03)t->sense=(struct exo_scsi_sense){0};
        return EXO_SCSI_GOOD;
    }
    if(exo_rm_check(m,t->slot,t->generation)||
       m->slot[t->slot].state==EXO_RM_QUIESCED)
        return exo_rs_error(t,2,0x3a);
    const struct exo_block *b=m->slot[t->slot].block;
    if(!exo_block_valid(b))return exo_rs_error(t,4,0x44);
    if(op==0x00||op==0x25||op==0x35){
        /* Whole-device flush only; no IMMED, partial range or PMI. */
        for(size_t i=1;i+1<len;i++)if(cdb[i])return exo_rs_error(t,5,0x24);
        if(op==0x00)return EXO_SCSI_GOOD;
        if(op==0x35)return exo_block_flush(b)?exo_rs_error(t,3,0x0c):EXO_SCSI_GOOD;
        unsigned char response[8];
        uint64_t last=b->sectors-1;
        exo_scsi_put32(response,last>UINT32_MAX?UINT32_MAX:(uint32_t)last);
        exo_scsi_put32(response+4,b->sector_size);
        return exo_scsi_response(response,8,8,buf,cap,used)?
            exo_rs_error(t,5,0x24):EXO_SCSI_GOOD;
    }
    if(op==0x1a){
        /* MODE SENSE(6), all pages or header only, no block descriptors. */
        if((cdb[1]&~8u)||((cdb[2]!=0x3f)&&(cdb[2]!=0))||cdb[3])
            return exo_rs_error(t,5,0x24);
        unsigned char response[4]={3,0,b->readonly?0x80:0,0};
        return exo_scsi_response(response,4,cdb[4],buf,cap,used)?
            exo_rs_error(t,5,0x24):EXO_SCSI_GOOD;
    }
    if(cdb[1]||cdb[6])return exo_rs_error(t,5,0x24);
    uint64_t lba=exo_scsi_be32(cdb+2);
    size_t count=((size_t)cdb[7]<<8)|cdb[8];
    if(!count)return cap?exo_rs_error(t,5,0x24):EXO_SCSI_GOOD;
    if(lba>=b->sectors||count>b->sectors-lba)return exo_rs_error(t,5,0x21);
    if(!buf||count>cap/b->sector_size||cap!=count*b->sector_size)
        return exo_rs_error(t,5,0x24);
    int rc=op==0x28?exo_rm_read(m,t->slot,t->generation,lba,count,buf,cap):
                    exo_rm_write(m,t->slot,t->generation,lba,count,buf,cap);
    if(rc==EXO_BLK_READONLY)return exo_rs_error(t,7,0x27);
    if(rc)return exo_rs_error(t,3,op==0x28?0x11:0x0c);
    *used=cap;return EXO_SCSI_GOOD;
}
#endif
