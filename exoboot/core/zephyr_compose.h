/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_ZEPHYR_COMPOSE_H
#define EXO_ZEPHYR_COMPOSE_H
#include "zephyr_runtime.h"

#define EXO_ZCOMP_MAX_DIM 4096u
/* Stable, provider-owned CPU-visible snapshots. Stride is in bytes.
 * Guest and output use BGRX8888; overlay uses straight BGRA8888.
 * No physical scanout or writes to the guest surface. */
struct exo_zcomp_view {
    const unsigned char *pixels;
    size_t capacity,stride;
    unsigned width,height;
};
static inline size_t exo_zcomp_span(const struct exo_zcomp_view *v)
{
    if(!v||!v->pixels||!v->width||!v->height||
       v->width>EXO_ZCOMP_MAX_DIM||v->height>EXO_ZCOMP_MAX_DIM)return 0;
    size_t row=(size_t)v->width*4;
    if(v->stride<row||(size_t)(v->height-1)>(SIZE_MAX-row)/v->stride)return 0;
    size_t n=(size_t)(v->height-1)*v->stride+row;
    if(n>v->capacity||n>UINTPTR_MAX-(uintptr_t)v->pixels)return 0;
    return n;
}
static inline int exo_zcomp_overlap(const void *a,size_t an,const void *b,size_t bn)
{
    uintptr_t x=(uintptr_t)a,y=(uintptr_t)b;
    return x<y+bn&&y<x+an;
}
/* All validation precedes output writes. Provider serializes frames and
 * ensures distinct physical backing even for virtual aliases. Hidden
 * mode copies the fresh OS frame, never restores a stale saved image. */
static inline int exo_zcomp_frame(const struct exo_zr *r,
    const struct exo_zcomp_view *guest,const struct exo_zcomp_view *overlay,
    unsigned char *output,size_t capacity,size_t stride)
{
    if(!r||!r->enabled||(r->context!=EXO_ZCTX_GUEST&&r->context!=EXO_ZCTX_NATIVE_OS))
        return -1;
    size_t gn=exo_zcomp_span(guest);
    if(!gn)return -1;
    struct exo_zcomp_view dst={output,capacity,stride,guest->width,guest->height};
    size_t dn=exo_zcomp_span(&dst);
    struct exo_zs_rect rect=exo_zs_overlay_rect(guest->width,guest->height);
    if(!dn||!rect.width||r->rect.x!=rect.x||r->rect.y!=rect.y||
       r->rect.width!=rect.width||r->rect.height!=rect.height||
       exo_zcomp_overlap(guest->pixels,gn,output,dn))return -1;
    if(r->visible){
        size_t on=exo_zcomp_span(overlay);
        if(!on||overlay->width!=rect.width||overlay->height!=rect.height||
           exo_zcomp_overlap(overlay->pixels,on,output,dn))return -1;
    }
    for(unsigned y=0;y<guest->height;++y){
        const unsigned char *src=guest->pixels+(size_t)y*guest->stride;
        unsigned char *dstrow=output+(size_t)y*stride;
        memcpy(dstrow,src,(size_t)guest->width*4);
        if(!r->visible)continue;
        const unsigned char *o=overlay->pixels+(size_t)y*overlay->stride;
        unsigned char *d=dstrow+(size_t)rect.x*4;
        for(unsigned x=0;x<rect.width;++x,o+=4,d+=4){
            unsigned alpha=o[3];
            for(unsigned c=0;c<3;++c)
                d[c]=(unsigned char)((o[c]*alpha+d[c]*(255-alpha)+127)/255);
        }
    }
    return 0;
}
#endif
