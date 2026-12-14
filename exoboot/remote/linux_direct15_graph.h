/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_LD15_HISTORY_GRAPH_H
#define EXO_LD15_HISTORY_GRAPH_H
#include "linux_direct15_live.h"

#define LD15_GRAPH_METRICS 4u
#define LD15_GRAPH_SCALE 1000u
struct ld15_graph_point {
    uint32_t x,valid;
    uint64_t value[LD15_GRAPH_METRICS];
};
struct ld15_graph {
    uint32_t count;
    uint64_t duration_ms,max[LD15_GRAPH_METRICS];
    struct ld15_graph_point points[LD15_LIVE_CAPACITY];
};
/* Checked integer scaling: no floating point or overflow on BPMP. */
static inline int ld15_graph_muldiv(uint64_t a,uint32_t b,uint64_t d,uint64_t *out)
{
    if(!d||!out||(b&&a>UINT64_MAX/b))return 0;
    *out=a*b/d;return 1;
}
static inline int ld15_graph_build(struct ld15_graph *g,const struct ld15_live_ring *r)
{
    if(!g)return 0;
    memset(g,0,sizeof *g);
    if(!r||!r->count||r->count>LD15_LIVE_CAPACITY||r->next>=LD15_LIVE_CAPACITY)return 0;
    const uint32_t *first=ld15_live_at(r,0),*last=ld15_live_at(r,r->count-1);
    if(!ld15_live_valid(first)||!ld15_live_valid(last)||first[7]!=last[7])return 0;
    uint64_t origin=ld15_live_u64(first,5),end=ld15_live_u64(last,5);
    if(end<origin||(r->count>1&&end==origin))return 0;
    if(!ld15_graph_muldiv(end-origin,1000,first[7],&g->duration_ms))return 0;
    g->max[0]=1;g->max[1]=10000;g->max[2]=128;g->max[3]=8388608;
    for(unsigned i=0;i<r->count;i++){
        const uint32_t *p=ld15_live_at(r,i);
        uint64_t tick=ld15_live_u64(p,5),x=0;
        if(!ld15_live_valid(p)||p[7]!=first[7]||tick<origin||tick>end||
           (end!=origin&&!ld15_graph_muldiv(tick-origin,LD15_GRAPH_SCALE,end-origin,&x)))goto fail;
        struct ld15_graph_point *q=&g->points[i];
        q->x=(uint32_t)x;q->valid=12;
        q->value[2]=ld15_live_u64(p,34);q->value[3]=ld15_live_u64(p,36);
        if(i){
            const uint32_t *prev=ld15_live_at(r,i-1);
            uint64_t old=ld15_live_u64(prev,5);
            if(tick<=old||p[0]<=prev[0])goto fail;
            uint64_t d[11];
            for(unsigned k=0;k<15;k++){
                if(k==11||k==12)continue;
                uint64_t a=ld15_live_u64(p,12+2*k),b=ld15_live_u64(prev,12+2*k);
                if(a<b)goto fail;
                if(k<11)d[k]=a-b;
            }
            if(d[4]>UINT64_MAX-d[5]||d[9]>UINT64_MAX-d[10])goto fail;
            uint64_t attempts=d[4]+d[5];
            if(d[3]>d[4]||d[6]>d[5]||d[8]>d[5]||d[2]>attempts||
               d[9]+d[10]>attempts||d[6]>UINT64_MAX/65536u||d[7]>d[6]*65536u)goto fail;
            if(ld15_graph_muldiv(d[1],p[7],tick-old,&q->value[0])){
                q->valid|=1;
                if(q->value[0]>g->max[0])g->max[0]=q->value[0];
            }
            if(attempts&&ld15_graph_muldiv(d[4],10000,attempts,&q->value[1]))q->valid|=2;
        }
    }
    g->count=r->count;return 1;
fail:
    memset(g,0,sizeof *g);return 0;
}
#endif
