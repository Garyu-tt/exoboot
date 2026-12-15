/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_IRIS_PRESENT_H
#define EXO_IRIS_PRESENT_H
#include "iris_scene.h"

/* CPU reference damage compositor and two caller-owned output buffers.
 * Coordinates are half-open. An empty rectangle is {0,0,0,0}. The
 * accumulated bounding box is conservative, not an exact region list. */
struct exo_iris_rect { unsigned x,y,w,h; };
static inline int exo_iris_rect_valid(struct exo_iris_rect r,unsigned w,unsigned h)
{
    if(!r.w||!r.h)return !r.x&&!r.y&&!r.w&&!r.h;
    return r.x<=w&&r.y<=h&&r.w<=w-r.x&&r.h<=h-r.y;
}
static inline struct exo_iris_rect exo_iris_rect_union(struct exo_iris_rect a,
    struct exo_iris_rect b)
{
    if(!a.w)return b;
    if(!b.w)return a;
    unsigned x=a.x<b.x?a.x:b.x,y=a.y<b.y?a.y:b.y;
    unsigned x2=a.x+a.w>b.x+b.w?a.x+a.w:b.x+b.w;
    unsigned y2=a.y+a.h>b.y+b.h?a.y+a.h:b.y+b.h;
    return (struct exo_iris_rect){x,y,x2-x,y2-y};
}
static inline struct exo_iris_rect exo_iris_rect_intersect(struct exo_iris_rect a,
    struct exo_iris_rect b)
{
    unsigned x=a.x>b.x?a.x:b.x,y=a.y>b.y?a.y:b.y;
    unsigned x2=a.x+a.w<b.x+b.w?a.x+a.w:b.x+b.w;
    unsigned y2=a.y+a.h<b.y+b.h?a.y+a.h:b.y+b.h;
    if(x>=x2||y>=y2)return (struct exo_iris_rect){0};
    return (struct exo_iris_rect){x,y,x2-x,y2-y};
}
static inline struct exo_iris_rect exo_iris_layer_rect(const struct exo_iris_layer *l)
{return (struct exo_iris_rect){l->x,l->y,l->view.width,l->view.height};}
static inline int exo_iris_view_equal(const struct exo_iris_view *a,const struct exo_iris_view *b)
{
    return a->pixels==b->pixels&&a->capacity==b->capacity&&a->stride==b->stride&&
        a->width==b->width&&a->height==b->height;
}
static inline struct exo_iris_view exo_iris_crop(struct exo_iris_view v,
    unsigned x,unsigned y,unsigned w,unsigned h)
{
    size_t off=(size_t)y*v.stride+(size_t)x*4;
    v.pixels+=off;v.capacity-=off;v.width=w;v.height=h;return v;
}
struct exo_iris_buffer { unsigned char *pixels; size_t capacity,stride; };
struct exo_iris_present {
    unsigned width,height,front,front_valid,pending;
    struct exo_iris_buffer buffers[2];
    struct exo_iris_rect stale[2];
    struct exo_iris_scene previous;
    struct exo_iris_view previous_base;
    unsigned have_previous;
};
static inline struct exo_iris_view exo_iris_buffer_view(struct exo_iris_buffer b,
    unsigned w,unsigned h)
{return (struct exo_iris_view){b.pixels,b.capacity,b.stride,w,h};}
/* Fresh instance only. Both outputs initially require full composition.
 * Provider owns the buffers and the exclusive, serialized lifecycle. */
static inline int exo_iris_present_init(struct exo_iris_present *p,unsigned w,unsigned h,
    struct exo_iris_buffer a,struct exo_iris_buffer b)
{
    if(!p)return -1;
    struct exo_iris_view av=exo_iris_buffer_view(a,w,h),bv=exo_iris_buffer_view(b,w,h);
    size_t an=exo_iris_span(&av),bn=exo_iris_span(&bv);
    if(!an||!bn||exo_iris_overlap(a.pixels,an,b.pixels,bn)||
       exo_iris_overlap(p,sizeof *p,a.pixels,an)||
       exo_iris_overlap(p,sizeof *p,b.pixels,bn))return -1;
    *p=(struct exo_iris_present){.width=w,.height=h,.buffers={a,b},
        .stale={{0,0,w,h},{0,0,w,h}}};return 0;
}
/* Compare metadata only; previous pixel backing is never dereferenced.
 * Geometry, visibility, generation, z or backing changes mark both old
 * and new bounds. In-place pixel changes require explicit caller damage. */
static inline struct exo_iris_rect exo_iris_scene_damage(const struct exo_iris_scene *old,
    const struct exo_iris_scene *now)
{
    struct exo_iris_rect d={0};
    for(unsigned i=0;i<EXO_IRIS_MAX_LAYERS;++i){
        const struct exo_iris_surface *a=&old->surfaces[i],*b=&now->surfaces[i];
        unsigned av=a->generation&&a->visible,bv=b->generation&&b->visible;
        if(!av&&!bv)continue;
        if(av&&bv&&a->generation==b->generation&&a->z==b->z&&
           a->layer.x==b->layer.x&&a->layer.y==b->layer.y&&
           exo_iris_view_equal(&a->layer.view,&b->layer.view))continue;
        if(av)d=exo_iris_rect_union(d,exo_iris_layer_rect(&a->layer));
        if(bv)d=exo_iris_rect_union(d,exo_iris_layer_rect(&b->layer));
    }
    return d;
}
/* Prepare one back buffer. Damage is in screen coordinates and must
 * cover all in-place base/layer pixel changes since the last successful
 * prepare. Different base backing conservatively invalidates the frame.
 * Return a candidate index; caller must acknowledge before preparing again.
 * Front is unchanged until acknowledgement of completed presentation and
 * retirement of the former front. No hardware fence or vsync implied. */
static inline int exo_iris_present_prepare(struct exo_iris_present *p,
    const struct exo_iris_scene *s,const struct exo_iris_view *base,
    struct exo_iris_rect damage,unsigned *candidate)
{
    if(!p||!s||!base||!candidate||p->pending||p->front>1||
       s->width!=p->width||s->height!=p->height||
       base->width!=p->width||base->height!=p->height||
       !exo_iris_rect_valid(damage,p->width,p->height))return -1;
    size_t bn=exo_iris_span(base);
    if(!bn)return -1;
    unsigned ids[EXO_IRIS_MAX_LAYERS],count=0;
    for(unsigned i=0;i<EXO_IRIS_MAX_LAYERS;++i){
        const struct exo_iris_surface *v=&s->surfaces[i];
        if(!v->generation||!v->visible)continue;
        if(!exo_iris_scene_layer_valid(s,&v->layer))return -1;
        unsigned j=count;
        while(j&&s->surfaces[ids[j-1]].z>v->z){ids[j]=ids[j-1];--j;}
        ids[j]=i;++count;
    }
    for(unsigned k=0;k<2;++k){
        struct exo_iris_view out=exo_iris_buffer_view(p->buffers[k],p->width,p->height);
        size_t n=exo_iris_span(&out);
        if(!n||exo_iris_overlap(base->pixels,bn,out.pixels,n)||
           exo_iris_overlap(p,sizeof *p,out.pixels,n)||
           exo_iris_overlap(s,sizeof *s,out.pixels,n)||
           exo_iris_overlap(base,sizeof *base,out.pixels,n)||
           exo_iris_overlap(candidate,sizeof *candidate,out.pixels,n))return -1;
        for(unsigned i=0;i<count;++i){
            const struct exo_iris_view *v=&s->surfaces[ids[i]].layer.view;
            if(exo_iris_overlap(v->pixels,exo_iris_span(v),out.pixels,n))return -1;
        }
    }
    if(!p->have_previous||!exo_iris_view_equal(base,&p->previous_base))
        damage=(struct exo_iris_rect){0,0,p->width,p->height};
    else damage=exo_iris_rect_union(damage,exo_iris_scene_damage(&p->previous,s));
    struct exo_iris_rect dirty[2]={exo_iris_rect_union(p->stale[0],damage),
        exo_iris_rect_union(p->stale[1],damage)};
    unsigned back=p->front^1u;
    struct exo_iris_rect r=dirty[back];
    if(r.w){
        struct exo_iris_view g=exo_iris_crop(*base,r.x,r.y,r.w,r.h);
        struct exo_iris_layer layers[EXO_IRIS_MAX_LAYERS];unsigned n=0;
        for(unsigned i=0;i<count;++i){
            const struct exo_iris_layer *l=&s->surfaces[ids[i]].layer;
            struct exo_iris_rect q=exo_iris_rect_intersect(r,exo_iris_layer_rect(l));
            if(!q.w)continue;
            layers[n++]=(struct exo_iris_layer){
                exo_iris_crop(l->view,q.x-l->x,q.y-l->y,q.w,q.h),q.x-r.x,q.y-r.y};
        }
        struct exo_iris_buffer b=p->buffers[back];
        size_t off=(size_t)r.y*b.stride+(size_t)r.x*4;
        if(exo_iris_frame(&g,layers,n,b.pixels+off,b.capacity-off,b.stride))return -1;
    }
    p->stale[0]=dirty[0];p->stale[1]=dirty[1];
    p->stale[back]=(struct exo_iris_rect){0};
    p->previous=*s;p->previous_base=*base;p->have_previous=1;
    p->pending=1;*candidate=back;return 0;
}
/* success means the new buffer is now displayed and the previous one
 * is no longer in use. Failure means candidate is not being scanned.
 * An asynchronous platform adapter must wait for real completion first. */
static inline int exo_iris_present_ack(struct exo_iris_present *p,unsigned candidate,
    unsigned success)
{
    if(!p||!p->pending||candidate!=(p->front^1u)||success>1)return -1;
    if(success){p->front=candidate;p->front_valid=1;}
    p->pending=0;return 0;
}
#endif
