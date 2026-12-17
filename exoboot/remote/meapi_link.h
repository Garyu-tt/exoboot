/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_MEAPI_LINK_H
#define EXO_MEAPI_LINK_H
#include "meapi_mux.h"
#include "usb_passive.h"
#include "meapi_screen.h"
#include "meapi_admin.h"
/* Fixed-size bulk slots. A short transfer is fatal; padding must be zero.
 * HELLO uses EMH1 with ch=seq=len=0 and a caller-selected nonzero epoch.
 * Replies use EMR1 and three little-endian words: status, value A, value B.
 * The generation is a correlation value, NOT an authentication token. */
#define MEAPI_HELLO 0x31484d45u
#define MEAPI_REPLY 0x31524d45u
enum meapi_link_status { ML_OK, ML_FULL, ML_DENIED, ML_BAD_REQUEST };
enum meapi_link_phase { ML_OFF, ML_ENUM, ML_RUN, ML_STOP };
enum meapi_transfer { ML_IDLE, ML_PENDING, ML_READY };
struct meapi_link {
    struct meapi_mux mux;
    struct meapi_packet packet;
    struct meapi_screen screen;
    int (*capture)(void);
    int (*capture_lz4)(void);
    uint32_t (*capture_delta)(uint32_t,int);
    size_t (*admin)(uint32_t,const struct meapi_packet*,uint8_t*,uint32_t*,uint32_t*,uint32_t*);
    uint8_t *rx,*tx;
    uint32_t generation,previous;
    enum meapi_link_phase phase;
    enum meapi_transfer in,out;
    unsigned turn;
};
static inline int meapi_link_start(struct meapi_link *s,uint8_t *rx,uint8_t *tx){
    if(!s||s->phase!=ML_OFF||!rx||!tx||rx==tx)return 0;
    s->rx=rx;s->tx=tx;s->generation=0;s->in=s->out=ML_IDLE;
    ms_clear(&s->screen);s->capture=NULL;s->capture_lz4=NULL;s->capture_delta=NULL;s->admin=NULL;s->turn=0;s->phase=ML_ENUM;return 1;
}
static inline void meapi_link_cancel(struct meapi_link *s){
    if(s->phase!=ML_OFF)s->phase=ML_STOP;
}
static inline int meapi_link_padding(const uint8_t *f,size_t n){
    for(size_t i=n;i<MEAPI_MUX_FRAME;i++)if(f[i])return 0;
    return 1;
}
static inline void meapi_link_reply_data(struct meapi_link *s,uint32_t ch,uint32_t seq,
                                    uint32_t status,uint32_t a,uint32_t b,const uint8_t *data,size_t n){
    uint8_t payload[12];
    exo_cmd_put(payload,status);exo_cmd_put(payload+4,a);exo_cmd_put(payload+8,b);
    memset(s->tx,0,MEAPI_MUX_FRAME);
    /* HELLO reply sequence is zero; normal reply echoes request sequence. */
    exo_cmd_put(s->tx,MEAPI_REPLY);exo_cmd_put(s->tx+4,ch);
    exo_cmd_put(s->tx+8,s->generation);exo_cmd_put(s->tx+12,seq);
    exo_cmd_put(s->tx+16,sizeof payload+n);
    memcpy(s->tx+MEAPI_MUX_HEADER,payload,sizeof payload);
    if(n)memcpy(s->tx+MEAPI_MUX_HEADER+sizeof payload,data,n);
    exo_cmd_put(s->tx+20,meapi_mux_crc(s->tx,MEAPI_MUX_HEADER+sizeof payload+n));
    s->out=ML_READY;
}
static inline void meapi_link_reply(struct meapi_link *s,uint32_t ch,uint32_t seq,
                                    uint32_t status,uint32_t a,uint32_t b){
    meapi_link_reply_data(s,ch,seq,status,a,b,NULL,0);
}
static inline void meapi_link_ingest(struct meapi_link *s){
    const uint8_t *f=s->rx;
    uint32_t magic=exo_cmd_get(f),ch=exo_cmd_get(f+4),gen=exo_cmd_get(f+8),
             seq=exo_cmd_get(f+12),len=exo_cmd_get(f+16);
    if(len>MEAPI_MUX_PAYLOAD||!meapi_link_padding(f,MEAPI_MUX_HEADER+len)||
       exo_cmd_get(f+20)!=meapi_mux_crc(f,MEAPI_MUX_HEADER+len)){
        s->phase=ML_STOP;return;
    }
    if(magic==MEAPI_HELLO||!s->generation){
        if(magic!=MEAPI_HELLO||ch||seq||len||!gen||gen==s->previous){
            s->phase=ML_STOP;return;
        }
        if(s->out!=ML_IDLE)return;
        /* RX complete, TX idle. Retire old software queues and snapshot
         * before accepting a different generation on the same USB link. */
        ms_clear(&s->screen);
        meapi_mux_init(&s->mux,gen);s->generation=s->previous=gen;
        meapi_link_reply(s,0,0,ML_OK,MEAPI_MUX_PAYLOAD,MEAPI_MUX_DEPTH);
        s->in=ML_IDLE;return;
    }
    /* Do not consume an RX slot if we cannot return a negative receipt.
     * Valid admissions can continue while TX is pending. */
    if(magic!=MEAPI_MUX_MAGIC||ch>=MEAPI_CHANNELS||gen!=s->generation||!len){
        s->phase=ML_STOP;return;
    }
    if(s->mux.lanes[ch].count==MEAPI_MUX_DEPTH&&s->out!=ML_IDLE)return;
    enum meapi_mux_result res=meapi_mux_ingest(&s->mux,f,MEAPI_MUX_HEADER+len);
    if(res==MUX_FULL){
        meapi_link_reply(s,ch,seq,ML_FULL,0,0);
    }else if(res!=MUX_OK){
        s->phase=ML_STOP;return;
    }
    s->in=ML_IDLE;
}
static inline void meapi_link_dispatch(struct meapi_link *s,const struct exo_passive_io *io,void *ctx){
    if(!s->generation||s->out!=ML_IDLE||meapi_mux_next(&s->mux,&s->packet)!=MUX_OK)return;
    const struct meapi_packet *p=&s->packet;
    uint32_t status=ML_DENIED,a=0,b=0;
    /* Public PING and STATUS remain read-only. Privileged extensions use
     * the existing admin authentication boundary on the management lane. */
    if(s->admin&&p->channel==MEAPI_MANAGEMENT&&p->length>=4&&
       ((exo_cmd_get(p->payload)>=MA_CHALLENGE&&exo_cmd_get(p->payload)<=
#if defined(EXO_R228_PROFILE14_LAB)
       MA_LINUX_DIRECT14_READ
#elif defined(EXO_R228_PROFILE7_LAB)
       MA_R228_READ
#else
       MA_WATCHDOG_STATUS
#endif
       )
#ifdef EXO_LD16_INVENTORY
       ||exo_cmd_get(p->payload)==MA_LD16_RESERVATIONS
#if defined(EXO_LD16_SD_TRIAL) && defined(EXO_AB_TRIAL_HOLD)
       ||exo_cmd_get(p->payload)==MA_LD16_SD_TEST||exo_cmd_get(p->payload)==MA_LD16_SD_STATUS
#endif
#endif
       ||exo_cmd_get(p->payload)==MA_TELEMETRY_SNAPSHOT||
          exo_cmd_get(p->payload)==MA_TELEMETRY_HISTORY||
          exo_cmd_get(p->payload)==MA_INTERFACE)){
        size_t n=s->admin(s->generation,p,s->packet.payload,&status,&a,&b);
        if(n>MEAPI_MUX_PAYLOAD-12){s->phase=ML_STOP;return;}
        meapi_link_reply_data(s,p->channel,p->sequence,status,a,b,s->packet.payload,n);
        return;
    }
    if(p->channel==MEAPI_MANAGEMENT&&p->length>=4&&
       (exo_cmd_get(p->payload)==MS_CAPTURE_DELTA||exo_cmd_get(p->payload)==MS_CAPTURE_DELTA2)){
        if(p->length!=8)status=ML_BAD_REQUEST;
        else if(s->screen.pixels)status=ML_FULL;
        else if(s->capture_delta&&(b=s->capture_delta(exo_cmd_get(p->payload+4),exo_cmd_get(p->payload)==MS_CAPTURE_DELTA2))){
            status=ML_OK;a=s->screen.size;
        }
        meapi_link_reply(s,p->channel,p->sequence,status,a,b);
        return;
    }
    if(p->channel==MEAPI_MANAGEMENT&&p->length>=4&&
       (exo_cmd_get(p->payload)==MS_CAPTURE||exo_cmd_get(p->payload)==MS_CAPTURE_LZ4)){
        int (*capture)(void)=exo_cmd_get(p->payload)==MS_CAPTURE?s->capture:s->capture_lz4;
        if(p->length!=4)status=ML_BAD_REQUEST;
        else if(s->screen.pixels)status=ML_FULL;
        else if(capture&&capture()){status=ML_OK;a=s->screen.size;b=(MS_WIDTH<<16)|MS_HEIGHT;}
        meapi_link_reply(s,p->channel,p->sequence,status,a,b);
        return;
    }
    if(p->channel==MEAPI_MANAGEMENT&&p->length>=4&&
       (exo_cmd_get(p->payload)==MS_INFO||exo_cmd_get(p->payload)==MS_READ)){
        /* Reuse the consumed packet buffer for the result. No additional stack. */
        size_t n=ms_request(&s->screen,s->generation,p->payload,p->length,
                             s->packet.payload,&status,&a,&b);
        meapi_link_reply_data(s,p->channel,p->sequence,status,a,b,s->packet.payload,n);
        return;
    }
    if(p->channel==MEAPI_MANAGEMENT){
        if(p->length!=4)status=ML_BAD_REQUEST;
        else switch(exo_cmd_get(p->payload)){
            case EXO_PING:status=ML_OK;a=EXO_CMD_VERSION;b=3;break;
            case EXO_STATUS:status=ML_OK;if(io->status)io->status(ctx,&a,&b);break;
            default:break;
        }
    }
    meapi_link_reply(s,p->channel,p->sequence,status,a,b);
}
/* One transport callback per tick, alternating RX and TX. DMA buffers
 * are not reused while pending; stop must retire both before OFF. */
static inline void meapi_link_step(struct meapi_link *s,const struct exo_passive_io *io,void *ctx){
    int r;size_t n=0;
    if(s->phase==ML_OFF)return;
    if(s->phase==ML_STOP){
        if(io->stop(ctx)==EXOP_OK){ms_clear(&s->screen);s->phase=ML_OFF;s->rx=s->tx=NULL;}
        return;
    }
    if(s->phase==ML_ENUM){
        r=io->enumerate(ctx);
        if(r==EXOP_OK)s->phase=ML_RUN;
        else if(r==EXOP_FAIL)s->phase=ML_STOP;
        return;
    }
    if((s->turn++&1u)==0){
        switch(s->in){
        case ML_IDLE:
            memset(s->rx,0,MEAPI_MUX_FRAME);
            if(io->receive(ctx,s->rx,MEAPI_MUX_FRAME)==EXOP_OK)s->in=ML_PENDING;
            else s->phase=ML_STOP;
            return;
        case ML_PENDING:
            r=io->received(ctx,&n);
            if(r==EXOP_WAIT)return;
            if(r!=EXOP_OK||n!=MEAPI_MUX_FRAME)s->phase=ML_STOP;
            else s->in=ML_READY;
            return;
        case ML_READY:meapi_link_ingest(s);return;
        }
    }
    switch(s->out){
    case ML_IDLE:meapi_link_dispatch(s,io,ctx);return;
    case ML_READY:
        if(io->send(ctx,s->tx,MEAPI_MUX_FRAME)==EXOP_OK)s->out=ML_PENDING;
        else s->phase=ML_STOP;
        return;
    case ML_PENDING:
        r=io->sent(ctx,&n);
        if(r==EXOP_WAIT)return;
        if(r!=EXOP_OK||n!=MEAPI_MUX_FRAME)s->phase=ML_STOP;
        else s->out=ML_IDLE;
        return;
    }
}
#endif
