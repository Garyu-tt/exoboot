/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_MEAPI_PAD_H
#define EXO_MEAPI_PAD_H
#include "meapi_mux.h"
#define MP_TIMEOUT 250u
#define MP_MASK 0x00ff3fffu
struct meapi_pad { uint32_t buttons,axes[4],triggers[2],at; int active; };
static inline void mp_clear(struct meapi_pad *p){ memset(p,0,sizeof *p); }
static inline int mp_set(struct meapi_pad *p,const uint8_t *q,size_t n,uint32_t now){
    if(n!=32)return 0;
    uint32_t buttons=exo_cmd_get(q+4),v[6];
    if(buttons&~MP_MASK)return 0;
    for(unsigned i=0;i<6;i++){
        v[i]=exo_cmd_get(q+8+4*i);
        if(v[i]>(i<4?4095u:255u))return 0;
    }
    p->buttons=buttons;
    for(unsigned i=0;i<4;i++)p->axes[i]=v[i];
    for(unsigned i=0;i<2;i++)p->triggers[i]=v[4+i];
    p->at=now;p->active=1;return 1;
}
static inline int mp_live(struct meapi_pad *p,uint32_t now){
    if(p->active&&(uint32_t)(now-p->at)>=MP_TIMEOUT)mp_clear(p);
    return p->active;
}
#endif
