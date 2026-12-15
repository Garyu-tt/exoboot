/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_VIRTUAL_MSC_DEVICE_H
#define EXO_VIRTUAL_MSC_DEVICE_H
#include "usb_msc_bot.h"
#include "../remote/usb_descriptor.h"

/* Serialized USB2 device model, one interface, two bulk endpoints and
 * two LUNs. The caller owns the USB transfer and status stages; address
 * changes take effect only after a successful status stage. No physical
 * gadget or guest xHCI registration is performed here. */
struct exo_msc_device {
    struct exo_usb_descriptors desc;
    struct exo_bot bot;
    unsigned address, configuration, halt_in, halt_out;
    unsigned pending_address, address_pending;
};
enum { EXO_MSC_OK=0, EXO_MSC_STALL=-1 };
static inline int exo_msc_init(struct exo_msc_device *d,uint16_t vid,uint16_t pid)
{
    if(!d)return EXO_MSC_STALL;
    struct exo_msc_device v={0};
    if(exo_usb_describe(&v.desc,vid,pid,1))return EXO_MSC_STALL;
    v.desc.config[14]=v.desc.other[14]=8; /* Mass storage */
    v.desc.config[15]=v.desc.other[15]=6; /* SCSI transparent */
    v.desc.config[16]=v.desc.other[16]=0x50; /* BOT */
    *d=v;return 0;
}
static inline void exo_msc_bus_reset(struct exo_msc_device *d)
{
    if(!d)return;
    d->address=d->configuration=d->halt_in=d->halt_out=0;
    d->address_pending=d->pending_address=0;exo_bot_reset(&d->bot);
}
static inline unsigned exo_msc_get16(const unsigned char *p)
{return (unsigned)p[0]|((unsigned)p[1]<<8);}
static inline int exo_msc_reply(const unsigned char *src,size_t count,unsigned length,
                               void *out,size_t cap,size_t *used)
{
    if(count>length)count=length;
    if(count>cap||(!out&&count))return EXO_MSC_STALL;
    if(count)memcpy(out,src,count);
    *used=count;return 0;
}
/* New setup aborts an uncommitted address change. Status is reported by
 * the caller; other supported zero-data requests execute synchronously. */
static inline void exo_msc_status_complete(struct exo_msc_device *d,int success)
{
    if(!d)return;
    if(d->address_pending&&success)d->address=d->pending_address;
    d->address_pending=d->pending_address=0;
}
static inline int exo_msc_control(struct exo_msc_device *d,const unsigned char *setup,
    size_t setup_len,void *out,size_t cap,size_t *used)
{
    if(!used)return EXO_MSC_STALL;
    *used=0;
    if(!d||!setup||setup_len!=8)return EXO_MSC_STALL;
    d->address_pending=d->pending_address=0;
    unsigned bm=setup[0],req=setup[1],val=exo_msc_get16(setup+2),
        idx=exo_msc_get16(setup+4),len=exo_msc_get16(setup+6);
    unsigned char reply[2]={0,0};
    if(!(bm&0x80)&&(len||cap||out))return EXO_MSC_STALL;
    if(bm==0x80&&req==6&&!idx&&!(val&255u)){
        switch(val>>8){
        case 1:return exo_msc_reply(d->desc.device,18,len,out,cap,used);
        case 2:return exo_msc_reply(d->desc.config,32,len,out,cap,used);
        case 6:return exo_msc_reply(d->desc.qualifier,10,len,out,cap,used);
        case 7:return exo_msc_reply(d->desc.other,32,len,out,cap,used);
        default:return EXO_MSC_STALL;
        }
    }
    if(bm==0&&req==5&&!idx&&val<=127&&!d->configuration){
        d->pending_address=val;d->address_pending=1;return 0;
    }
    if(bm==0&&req==9&&!idx&&val<=1&&d->address){
        d->configuration=val;d->halt_in=d->halt_out=0;exo_bot_reset(&d->bot);return 0;
    }
    if(bm==0x80&&req==8&&!val&&!idx&&len==1){
        reply[0]=(unsigned char)d->configuration;
        return exo_msc_reply(reply,1,len,out,cap,used);
    }
    if(bm==0x80&&req==0&&!val&&!idx&&len==2){
        reply[0]=1; /* self-powered, no remote wake */
        return exo_msc_reply(reply,2,len,out,cap,used);
    }
    if(!d->configuration)return EXO_MSC_STALL;
    if(bm==0xa1&&req==0xfe&&!val&&!idx&&len==1){
        reply[0]=1;return exo_msc_reply(reply,1,len,out,cap,used);
    }
    if(bm==0x21&&req==0xff&&!val&&!idx){exo_bot_reset(&d->bot);return 0;}
    if(bm==0x81&&!val&&!idx&&((req==10&&len==1)||(req==0&&len==2)))
        return exo_msc_reply(reply,len,len,out,cap,used);
    if(bm==1&&req==11&&!val&&!idx){
        exo_bot_reset(&d->bot);d->halt_in=d->halt_out=0;return 0;
    }
    if(idx!=1&&idx!=0x81)return EXO_MSC_STALL;
    unsigned *halt=idx==1?&d->halt_out:&d->halt_in;
    if(bm==0x82&&req==0&&!val&&len==2){
        reply[0]=(unsigned char)*halt;return exo_msc_reply(reply,2,len,out,cap,used);
    }
    if(bm==2&&!val&&(req==1||req==3)){*halt=req==3;return 0;}
    return EXO_MSC_STALL;
}
/* Complete bulk transfers only, not USB packet assembly. Invalid CBW
 * requires class reset and endpoint halt clearing by the initiator. */
static inline int exo_msc_bulk(struct exo_msc_device *d,const struct exo_rm_manager *m,
    unsigned endpoint,void *buf,size_t n,size_t *used)
{
    if(!used)return EXO_MSC_STALL;
    *used=0;
    if(!d||!m||!d->configuration||!buf||
       (endpoint!=1&&endpoint!=0x81))return EXO_MSC_STALL;
    if(endpoint==1?d->halt_out:d->halt_in)return EXO_MSC_STALL;
    struct exo_bot *b=&d->bot;
    if(b->state==EXO_BOT_IDLE){
        if(endpoint!=1)return EXO_MSC_STALL;
        if(exo_bot_begin(b,m,buf,n)){d->halt_in=d->halt_out=1;return EXO_MSC_STALL;}
        *used=n;
        if(b->state==EXO_BOT_DATA&&b->direction==EXO_RS_NONE){
            size_t ignored=0;
            if(exo_bot_execute(b,m,EXO_RS_NONE,NULL,0,&ignored))return EXO_MSC_STALL;
        }
        return 0;
    }
    if(b->state==EXO_BOT_DATA){
        if(exo_bot_execute(b,m,endpoint==1?EXO_RS_OUT:EXO_RS_IN,buf,n,used))
            return EXO_MSC_STALL;
        return 0;
    }
    if(b->state==EXO_BOT_STATUS&&endpoint==0x81&&n>=EXO_BOT_CSW_SIZE){
        if(exo_bot_status(b,buf,EXO_BOT_CSW_SIZE))return EXO_MSC_STALL;
        *used=EXO_BOT_CSW_SIZE;return 0;
    }
    return EXO_MSC_STALL;
}
#endif
