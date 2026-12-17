/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_ZEPHYR_RUNTIME_H
#define EXO_ZEPHYR_RUNTIME_H
#include "zephyr_shell.h"
#include "zephyr_capabilities.h"

/* OS adapter owns rendering, focus and permitted service operations.
 * Pure state machine; no hardware access or firmware residency. */
enum { EXO_ZR_CONSUME_CHORD=1, EXO_ZR_SHOW=2, EXO_ZR_HIDE=4 };
struct exo_zr {
    struct exo_zs_registry registry;
    struct exo_zs_nav nav;
    struct exo_zs_rect rect;
    enum exo_zcap_context context;
    unsigned enabled,visible,armed,latched;
};
static inline int exo_zr_init(struct exo_zr *r,enum exo_zcap_context context,
    unsigned width,unsigned height)
{
    if(!r)return -1;
    *r=(struct exo_zr){0};
    exo_zs_reset(&r->nav);
    if((context!=EXO_ZCTX_GUEST&&context!=EXO_ZCTX_NATIVE_OS)||
       width<3||!height)return -1;
    r->context=context;r->rect=exo_zs_overlay_rect(width,height);r->enabled=1;
    return 0;
}
/* Physical chord only. Adapter must coordinate standalone key delivery;
 * this is not a full input router. */
static inline unsigned exo_zr_chord(struct exo_zr *r,int valid,int home,int capture)
{
    if(!r||!r->enabled)return 0;
    if(!valid){
        unsigned was=r->visible;
        r->visible=r->armed=r->latched=0;exo_zs_reset(&r->nav);
        return was?EXO_ZR_HIDE:0;
    }
    if(r->latched){
        if(!home&&!capture)r->latched=0;
        return EXO_ZR_CONSUME_CHORD;
    }
    if(!r->armed){
        if(!home&&!capture)r->armed=1;
        return 0;
    }
    if(home&&capture){
        r->latched=1;r->visible=!r->visible;
        exo_zs_reset(&r->nav);
        return EXO_ZR_CONSUME_CHORD|(r->visible?EXO_ZR_SHOW:EXO_ZR_HIDE);
    }
    return 0;
}
static inline unsigned exo_zr_stop(struct exo_zr *r)
{
    if(!r)return 0;
    unsigned was=r->visible;
    *r=(struct exo_zr){0};exo_zs_reset(&r->nav);
    return was?EXO_ZR_HIDE:0;
}
#endif
