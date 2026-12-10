/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef MEAPI_PROBE_H
#define MEAPI_PROBE_H
#include "meapi_ipc.h"
/* Cooperative diagnostic requester: no device control, no physical addresses.
 * The supervisor supplies a clock and a proven ordered shared-memory bus.
 * A stopped or failed test must never automatically reset a live guest. */
enum meapi_probe_phase { MP_NEW, MP_SEND, MP_WAIT, MP_PAUSE, MP_DONE, MP_FAILED };
enum { MP_COUNT=256, MP_PAUSE_AT=64, MP_PAUSE_MS=100, MP_TIMEOUT_MS=2000 };
struct meapi_probe {
    struct meapi_ipc_peer peer;
    uint32_t phase, completed, deadline, heartbeat, pause_delta, error;
};
static inline int mp_elapsed(uint32_t now,uint32_t deadline){
    return (uint32_t)(now-deadline)<0x80000000u;
}
static inline void mp_fail(struct meapi_probe *p,uint32_t reason){
    p->phase=MP_FAILED;p->error=reason;
}
static inline int mp_start(struct meapi_probe *p,const struct meapi_ipc_bus *b,uint32_t generation,uint32_t now){
    if(p->phase!=MP_NEW)return 0;
    if(!mi_attach(&p->peer,b,generation)){mp_fail(p,1);return 0;}
    p->phase=MP_SEND;p->deadline=now+MP_TIMEOUT_MS;return 1;
}
static inline void mp_tick(struct meapi_probe *p,const struct meapi_ipc_bus *b,uint32_t now){
    if(p->phase==MP_NEW||p->phase==MP_DONE||p->phase==MP_FAILED)return;
    if(!mi_valid(b,p->peer.generation)){mp_fail(p,2);return;}
    if(p->phase==MP_PAUSE){
        if(!mp_elapsed(now,p->deadline))return;
        p->pause_delta=mi_get(b,MI_HEARTBEAT)-p->heartbeat;
        if(!p->pause_delta){mp_fail(p,3);return;}
        p->phase=MP_SEND;p->deadline=now+MP_TIMEOUT_MS;return;
    }
    if(mp_elapsed(now,p->deadline)){mp_fail(p,4);return;}
    uint32_t op=(p->completed&1)?EXO_STATUS:EXO_PING;
    if(p->phase==MP_SEND){
        if(mi_submit(&p->peer,b,op)!=MI_OK){mp_fail(p,5);return;}
        p->phase=MP_WAIT;return;
    }
    if(p->phase==MP_WAIT){
        uint32_t a=0,v=0;
        enum meapi_ipc_result rc=mi_receive(&p->peer,b,&a,&v);
        if(rc==MI_WAIT)return;
        if(rc!=MI_OK||a!=(op==EXO_PING?EXO_CMD_VERSION:17u)||
           v!=(op==EXO_PING?3u:23u)){mp_fail(p,6);return;}
        ++p->completed;
        if(p->completed==MP_COUNT){p->phase=MP_DONE;return;}
        if(p->completed==MP_PAUSE_AT){
            p->heartbeat=mi_get(b,MI_HEARTBEAT);
            p->phase=MP_PAUSE;p->deadline=now+MP_PAUSE_MS;return;
        }
        p->phase=MP_SEND;p->deadline=now+MP_TIMEOUT_MS;
    }
}
#endif
