/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_IRIS_COMPOSE_H
#define EXO_IRIS_COMPOSE_H
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define EXO_IRIS_MAX_DIM 4096u
#define EXO_IRIS_MAX_LAYERS 16u
/* CPU reference compositor. Stable provider-owned BGRX8888 base/output,
 * straight BGRA8888 layers. Bottom-to-top order; no hardware ownership,
 * application dependencies, allocation or physical scanout. */
struct exo_iris_view {
    const unsigned char *pixels;
    size_t capacity,stride;
    unsigned width,height;
};
struct exo_iris_layer {
    struct exo_iris_view view;
    unsigned x,y;
};
static inline size_t exo_iris_span(const struct exo_iris_view *v)
{
    if(!v||!v->pixels||!v->width||!v->height||
       v->width>EXO_IRIS_MAX_DIM||v->height>EXO_IRIS_MAX_DIM)return 0;
    size_t row=(size_t)v->width*4;
    if(v->stride<row||(size_t)(v->height-1)>(SIZE_MAX-row)/v->stride)return 0;
    size_t n=(size_t)(v->height-1)*v->stride+row;
    if(n>v->capacity||n>UINTPTR_MAX-(uintptr_t)v->pixels)return 0;
    return n;
}
static inline int exo_iris_overlap(const void *a,size_t an,const void *b,size_t bn)
{
    uintptr_t x=(uintptr_t)a,y=(uintptr_t)b;
    return x<y+bn&&y<x+an;
}
/* Validate every layer before modifying output. Out-of-bounds layers
 * are rejected, not clipped. Caller serializes and guarantees disjoint
 * backing, including aliases through different virtual mappings.
 * Descriptors themselves must remain immutable and outside output. */
static inline int exo_iris_frame(const struct exo_iris_view *base,
    const struct exo_iris_layer *layers,size_t count,
    unsigned char *output,size_t capacity,size_t stride)
{
    size_t bn=exo_iris_span(base);
    if(!bn||count>EXO_IRIS_MAX_LAYERS||(count&&!layers))return -1;
    struct exo_iris_view dst={output,capacity,stride,base->width,base->height};
    size_t dn=exo_iris_span(&dst);
    if(!dn||exo_iris_overlap(base->pixels,bn,output,dn)||
       exo_iris_overlap(base,sizeof *base,output,dn))return -1;
    if(count&&exo_iris_overlap(layers,count*sizeof *layers,output,dn))return -1;
    for(size_t i=0;i<count;++i){
        const struct exo_iris_layer *l=&layers[i];
        size_t n=exo_iris_span(&l->view);
        if(!n||l->x>base->width||l->y>base->height||
           l->view.width>base->width-l->x||
           l->view.height>base->height-l->y||
           exo_iris_overlap(l->view.pixels,n,output,dn))return -1;
    }
    for(unsigned y=0;y<base->height;++y)
        memcpy(output+(size_t)y*stride,base->pixels+(size_t)y*base->stride,
               (size_t)base->width*4);
    for(size_t i=0;i<count;++i){
        const struct exo_iris_layer *l=&layers[i];
        for(unsigned y=0;y<l->view.height;++y){
            const unsigned char *s=l->view.pixels+(size_t)y*l->view.stride;
            unsigned char *d=output+(size_t)(l->y+y)*stride+(size_t)l->x*4;
            for(unsigned x=0;x<l->view.width;++x,s+=4,d+=4){
                unsigned alpha=s[3];
                for(unsigned c=0;c<3;++c)
                    d[c]=(unsigned char)((s[c]*alpha+d[c]*(255-alpha)+127)/255);
            }
        }
    }
    return 0;
}
#endif
