/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_USB_MSC_BOT_H
#define EXO_USB_MSC_BOT_H
#include "removable_scsi.h"

/* Bounded, serialized BOT transaction core. Controller supplies complete
 * CBW and data phases in owned bounce buffers. No endpoint/DMA handling,
 * partial-packet assembly, enumeration or full thirteen-case BOT matrix.
 * Unsupported phase combinations require transport reset. */
enum { EXO_BOT_CBW_SIZE=31, EXO_BOT_CSW_SIZE=13, EXO_BOT_MAX_DATA=65536 };
enum exo_bot_state { EXO_BOT_IDLE, EXO_BOT_DATA, EXO_BOT_STATUS, EXO_BOT_RESET_REQUIRED };
struct exo_bot {
    enum exo_bot_state state;
    struct exo_rs_target lun[2];
    uint32_t tag, length, residue;
    unsigned char cdb[16], cdb_len, selected, status;
    enum exo_rs_direction direction;
};
static inline uint32_t exo_bot_get32(const unsigned char *p)
{
    return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);
}
static inline void exo_bot_put32(unsigned char *p,uint32_t n)
{for(unsigned i=0;i<4;++i)p[i]=(unsigned char)(n>>(8*i));}
static inline void exo_bot_reset(struct exo_bot *b)
{if(b)*b=(struct exo_bot){0};}
static inline int exo_bot_phase_error(struct exo_bot *b)
{
    b->status=2;b->state=EXO_BOT_STATUS;return 0;
}
static inline int exo_bot_begin(struct exo_bot *b,const struct exo_rm_manager *m,
                               const unsigned char *cbw,size_t n)
{
    if(!b||!m||b->state!=EXO_BOT_IDLE)return -1;
    if(!cbw||n!=EXO_BOT_CBW_SIZE||exo_bot_get32(cbw)!=0x43425355u||
       (cbw[12]&0x7fu)||cbw[13]>1||!cbw[14]||cbw[14]>16){
        b->state=EXO_BOT_RESET_REQUIRED;return -1;
    }
    b->tag=exo_bot_get32(cbw+4);b->length=exo_bot_get32(cbw+8);
    b->residue=b->length;b->selected=cbw[13];b->cdb_len=cbw[14];b->status=0;
    memcpy(b->cdb,cbw+15,sizeof b->cdb);
    b->direction=!b->length?EXO_RS_NONE:(cbw[12]&0x80)?EXO_RS_IN:EXO_RS_OUT;
    struct exo_rs_target *t=&b->lun[b->selected];
    uint64_t generation=m->slot[b->selected].generation;
    if(t->generation!=generation)t->sense=(struct exo_scsi_sense){0};
    t->slot=b->selected;t->generation=generation;
    unsigned op=b->cdb[0];
    enum exo_rs_direction want;
    unsigned expected;
    switch(op){
    case 0x00:want=EXO_RS_NONE;expected=6;break;
    case 0x35:want=EXO_RS_NONE;expected=10;break;
    case 0x03:case 0x12:case 0x1a:want=EXO_RS_IN;expected=6;break;
    case 0x25:case 0x28:want=EXO_RS_IN;expected=10;break;
    case 0x2a:want=EXO_RS_OUT;expected=10;break;
    default:
        /* No unsupported OUT payload may reach a backing device. */
        if(b->length)return exo_bot_phase_error(b);
        exo_rs_error(t,5,0x20);b->status=1;b->state=EXO_BOT_STATUS;return 0;
    }
    if(b->cdb_len!=expected||b->length>EXO_BOT_MAX_DATA)
        return exo_bot_phase_error(b);
    /* Zero-allocation metadata and zero-block transfers are no-data
     * commands; pass their SCSI direction with zero capacity at execution. */
    int zero=(op==0x03||op==0x12||op==0x1a)?!b->cdb[4]:
        (op==0x28||op==0x2a)?!b->cdb[7]&&!b->cdb[8]:0;
    if((zero?EXO_RS_NONE:want)!=b->direction)return exo_bot_phase_error(b);
    if(op==0x28||op==0x2a){
        const struct exo_block *blk=m->slot[b->selected].block;
        size_t count=((size_t)b->cdb[7]<<8)|b->cdb[8];
        if(count&&exo_block_valid(blk)&&
           (count>EXO_BOT_MAX_DATA/blk->sector_size||
            b->length!=count*blk->sector_size))return exo_bot_phase_error(b);
    }
    if(op==0x25&&b->length<8)return exo_bot_phase_error(b);
    if((op==0x03||op==0x12||op==0x1a)&&b->length<b->cdb[4])
        return exo_bot_phase_error(b);
    b->state=EXO_BOT_DATA;return 0;
}
/* Exactly one complete data phase. A partial OUT never causes a write.
 * IN capacity may exceed the CBW transfer length; only that length is
 * exposed to the SCSI layer. The caller transmits actual bytes only. */
static inline int exo_bot_execute(struct exo_bot *b,const struct exo_rm_manager *m,
    enum exo_rs_direction dir,void *buffer,size_t n,size_t *actual)
{
    if(!actual)return -1;
    *actual=0;
    if(!b||!m||b->state!=EXO_BOT_DATA)return -1;
    if(dir!=b->direction||(b->length&&!buffer)||
       (dir==EXO_RS_IN?n<b->length:n!=b->length)||
       (dir==EXO_RS_NONE&&buffer))return exo_bot_phase_error(b);
    enum exo_rs_direction scsi=dir;
    if(dir==EXO_RS_NONE){
        if(b->cdb[0]==0x03||b->cdb[0]==0x12||b->cdb[0]==0x1a||b->cdb[0]==0x28)
            scsi=EXO_RS_IN;
        else if(b->cdb[0]==0x2a)scsi=EXO_RS_OUT;
    }
    size_t used=0;
    int r=exo_rs_execute(m,&b->lun[b->selected],b->cdb,b->cdb_len,
                         scsi,buffer,b->length,&used);
    if(used>b->length)return exo_bot_phase_error(b);
    b->status=r==EXO_SCSI_GOOD?0:1;
    b->residue=b->length-(uint32_t)used;*actual=used;
    b->state=EXO_BOT_STATUS;return 0;
}
static inline int exo_bot_status(struct exo_bot *b,unsigned char *out,size_t n)
{
    if(!b||b->state!=EXO_BOT_STATUS||!out||n!=EXO_BOT_CSW_SIZE)return -1;
    exo_bot_put32(out,0x53425355u);exo_bot_put32(out+4,b->tag);
    exo_bot_put32(out+8,b->residue);out[12]=b->status;
    b->state=b->status==2?EXO_BOT_RESET_REQUIRED:EXO_BOT_IDLE;
    return 0;
}
#endif
