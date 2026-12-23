/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_IRIS_SCENE_H
#define EXO_IRIS_SCENE_H
#include "iris_compose.h"

/* A serialized, local scene. The caller owns pixel backing and keeps it
 * immutable during composition and alive until replacement or removal.
 * Handles are lifecycle tokens, not access credentials. No allocation,
 * GPU ownership, display-server IPC or OS-specific code. */
struct exo_iris_handle { unsigned slot; uint64_t generation; };
struct exo_iris_surface {
    struct exo_iris_layer layer;
    uint64_t generation;
    int32_t z;
    unsigned visible;
};
struct exo_iris_scene {
    unsigned width,height;
    uint64_t epoch;
    struct exo_iris_surface surfaces[EXO_IRIS_MAX_LAYERS];
};
static inline int exo_iris_scene_init(struct exo_iris_scene *s,unsigned w,unsigned h)
{
    if(!s||!w||!h||w>EXO_IRIS_MAX_DIM||h>EXO_IRIS_MAX_DIM)return -1;
    *s=(struct exo_iris_scene){.width=w,.height=h};return 0;
}
static inline int exo_iris_scene_layer_valid(const struct exo_iris_scene *s,
    const struct exo_iris_layer *l)
{
    return s&&s->width&&s->height&&l&&exo_iris_span(&l->view)&&
        l->x<=s->width&&l->y<=s->height&&
        l->view.width<=s->width-l->x&&l->view.height<=s->height-l->y;
}
static inline struct exo_iris_surface *exo_iris_surface_get(struct exo_iris_scene *s,
    struct exo_iris_handle h)
{
    if(!s||h.slot>=EXO_IRIS_MAX_LAYERS||!h.generation||
       s->surfaces[h.slot].generation!=h.generation)return NULL;
    return &s->surfaces[h.slot];
}
static inline int exo_iris_surface_add(struct exo_iris_scene *s,
    const struct exo_iris_layer *l,int32_t z,struct exo_iris_handle *out)
{
    if(!out||!exo_iris_scene_layer_valid(s,l)||s->epoch==UINT64_MAX)return -1;
    for(unsigned i=0;i<EXO_IRIS_MAX_LAYERS;++i){
        if(s->surfaces[i].generation)continue;
        uint64_t generation=s->epoch+1;
        s->surfaces[i]=(struct exo_iris_surface){*l,generation,z,1};
        s->epoch=generation;*out=(struct exo_iris_handle){i,generation};return 0;
    }
    return -1;
}
static inline int exo_iris_surface_update(struct exo_iris_scene *s,
    struct exo_iris_handle h,const struct exo_iris_layer *l,int32_t z,unsigned visible)
{
    struct exo_iris_surface *p=exo_iris_surface_get(s,h);
    if(!p||visible>1||!exo_iris_scene_layer_valid(s,l))return -1;
    *p=(struct exo_iris_surface){*l,h.generation,z,visible};return 0;
}
static inline int exo_iris_surface_remove(struct exo_iris_scene *s,struct exo_iris_handle h)
{
    struct exo_iris_surface *p=exo_iris_surface_get(s,h);
    if(!p)return -1;
    *p=(struct exo_iris_surface){0};return 0;
}
/* Clear without resetting the generation counter. Existing handles
 * never become valid again during this scene's lifetime. */
static inline void exo_iris_scene_clear(struct exo_iris_scene *s)
{
    if(s)memset(s->surfaces,0,sizeof s->surfaces);
}
/* Visible layers sorted by z, then stable slot index for equal z.
 * The scene cannot be modified while its frame is being composed. */
static inline int exo_iris_scene_frame(const struct exo_iris_scene *s,
    const struct exo_iris_view *base,unsigned char *out,size_t cap,size_t stride)
{
    if(!s||!base||base->width!=s->width||base->height!=s->height)return -1;
    struct exo_iris_view dst={out,cap,stride,base->width,base->height};
    size_t n=exo_iris_span(&dst);
    if(!n||exo_iris_overlap(s,sizeof *s,out,n))return -1;
    struct exo_iris_layer layers[EXO_IRIS_MAX_LAYERS];
    unsigned ids[EXO_IRIS_MAX_LAYERS],count=0;
    for(unsigned i=0;i<EXO_IRIS_MAX_LAYERS;++i){
        const struct exo_iris_surface *p=&s->surfaces[i];
        if(!p->generation||!p->visible)continue;
        if(!exo_iris_scene_layer_valid(s,&p->layer))return -1;
        unsigned j=count;
        while(j&&s->surfaces[ids[j-1]].z>p->z){ids[j]=ids[j-1];--j;}
        ids[j]=i;++count;
    }
    for(unsigned i=0;i<count;++i)layers[i]=s->surfaces[ids[i]].layer;
    return exo_iris_frame(base,layers,count,out,cap,stride);
}
#endif
