/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_PASSIVE_H
#define EXO_PASSIVE_H
#include "usb_command.h"
/* Scheduler-neutral discovery service. No input ownership, storage, power
 * or execution callbacks. Each step calls at most one transport operation.
 * Driver owns DMA buffers until successful stop. */
enum exo_passive_phase { EXOP_OFF, EXOP_ENUM, EXOP_RX_START, EXOP_RX_WAIT,
                        EXOP_TX_START, EXOP_TX_WAIT, EXOP_STOP };
enum exo_passive_result { EXOP_FAIL=-1, EXOP_WAIT=0, EXOP_OK=1 };
struct exo_passive_io {
    int (*enumerate)(void *);
    int (*receive)(void *,uint8_t *,size_t);
    int (*received)(void *,size_t *);
    int (*send)(void *,const uint8_t *,size_t);
    int (*sent)(void *,size_t *);
    int (*stop)(void *);
    void (*status)(void *,uint32_t *,uint32_t *);
};
struct exo_passive {
    enum exo_passive_phase phase;
    uint32_t seq;
    unsigned exit_after_tx;
    uint8_t *rx,*tx;
};
static inline int exo_passive_start(struct exo_passive *s,uint8_t *rx,uint8_t *tx){
    if(!s||s->phase!=EXOP_OFF||!rx||!tx||rx==tx)return 0;
    s->rx=rx;s->tx=tx;s->seq=1;s->exit_after_tx=0;s->phase=EXOP_ENUM;
    return 1;
}
static inline void exo_passive_cancel(struct exo_passive *s){
    if(s->phase!=EXOP_OFF)s->phase=EXOP_STOP;
}
static inline void exo_passive_step(struct exo_passive *s,const struct exo_passive_io *io,void *ctx){
    int res; size_t n=0;
    switch(s->phase){
    case EXOP_OFF:return;
    case EXOP_ENUM:
        res=io->enumerate(ctx);
        if(res==EXOP_OK)s->phase=EXOP_RX_START;
        else if(res==EXOP_FAIL)s->phase=EXOP_STOP;
        return;
    case EXOP_RX_START:
        memset(s->rx,0,EXO_CMD_SIZE);
        s->phase=io->receive(ctx,s->rx,EXO_CMD_SIZE)==EXOP_OK?EXOP_RX_WAIT:EXOP_STOP;
        return;
    case EXOP_RX_WAIT:{
        res=io->received(ctx,&n);
        if(res==EXOP_WAIT)return;
        if(res!=EXOP_OK||n!=EXO_CMD_SIZE){s->phase=EXOP_STOP;return;}
        unsigned status=exo_cmd_check(s->rx,n,s->seq);
        if(status==EXO_BAD_FRAME||status==EXO_BAD_SEQUENCE){s->phase=EXOP_STOP;return;}
        uint32_t op=exo_cmd_get(s->rx+12),a=0,b=0;
        if(!status){
            switch(op){
            case EXO_PING:a=EXO_CMD_VERSION;b=7u;break;
            case EXO_STATUS:if(io->status)io->status(ctx,&a,&b);break;
            case EXO_EXIT:s->exit_after_tx=1;break;
            default:status=EXO_BAD_COMMAND;break;
            }
        }
        exo_cmd_frame(s->tx,s->seq,op,status,a,b);
        s->phase=EXOP_TX_START;return;
    }
    case EXOP_TX_START:
        s->phase=io->send(ctx,s->tx,EXO_CMD_SIZE)==EXOP_OK?EXOP_TX_WAIT:EXOP_STOP;
        return;
    case EXOP_TX_WAIT:
        res=io->sent(ctx,&n);
        if(res==EXOP_WAIT)return;
        if(res!=EXOP_OK||n!=EXO_CMD_SIZE||s->exit_after_tx||s->seq==UINT32_MAX){
            s->phase=EXOP_STOP;return;
        }
        ++s->seq;s->phase=EXOP_RX_START;return;
    case EXOP_STOP:
        if(io->stop(ctx)==EXOP_OK){s->phase=EXOP_OFF;s->rx=s->tx=0;}
        return;
    }
}
#endif
