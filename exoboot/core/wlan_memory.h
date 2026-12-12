/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_WLAN_MEMORY_H
#define EXO_WLAN_MEMORY_H
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "credential_entropy.h"
/* Bounded private arena supplied by the owner, not the global BDK heap.
 * Serialized, no DMA or retained pointers after teardown. Metadata is
 * external to the arena. Pointer identity cannot detect reuse (ABA). */
#define WM_SLOTS 128u
#define WM_ALIGN 16u
#define WM_LIMIT (256u*1024u)
struct wm_slot {size_t offset,size,span;};
struct wm_arena {
    uint8_t *base;
    size_t capacity,used,peak;
    unsigned active,fault;
    struct wm_slot slot[WM_SLOTS];
};
static inline int wm_begin(struct wm_arena *m,void *base,size_t n)
{
    if(!m||m->active||m->fault||!base||!n||n>WM_LIMIT||n%WM_ALIGN||
       (uintptr_t)base%WM_ALIGN||UINTPTR_MAX-(uintptr_t)base<n)return 0;
    uintptr_t a=(uintptr_t)base,b=(uintptr_t)m;
    if(a<=b ? b-a<n : a-b<sizeof *m)return 0;
    *m=(struct wm_arena){.base=base,.capacity=n,.active=1};
    er_wipe(base,n);return 1;
}
static inline unsigned wm_find(const struct wm_arena *m,const void *p)
{
    for(unsigned i=0;i<WM_SLOTS;i++)
        if(m->slot[i].span&&m->base+m->slot[i].offset==p)return i;
    return WM_SLOTS;
}
static inline void *wm_alloc(struct wm_arena *m,size_t n)
{
    if(!m||!m->active||m->fault)return NULL;
    if(!n)n=1;
    if(n>m->capacity)return NULL;
    size_t span=(n+WM_ALIGN-1)&~(size_t)(WM_ALIGN-1);
    unsigned slot=WM_SLOTS;
    for(unsigned i=0;i<WM_SLOTS;i++)if(!m->slot[i].span){slot=i;break;}
    if(slot==WM_SLOTS)return NULL;
    size_t pos=0;
    /* First fit, bounded by live slots. No in-band headers to corrupt. */
    for(unsigned pass=0;pass<=WM_SLOTS;pass++){
        if(pos>m->capacity-span)return NULL;
        size_t next=pos;
        for(unsigned i=0;i<WM_SLOTS;i++){
            const struct wm_slot *s=&m->slot[i];
            if(s->span&&s->offset<pos+span&&pos<s->offset+s->span&&
                next<s->offset+s->span)next=s->offset+s->span;
        }
        if(next==pos){
            m->slot[slot]=(struct wm_slot){pos,n,span};
            m->used+=span;if(m->peak<m->used)m->peak=m->used;
            memset(m->base+pos,0,span);return m->base+pos;
        }
        pos=next;
    }
    m->fault=1;return NULL;
}
static inline int wm_free(struct wm_arena *m,void *p)
{
    if(!p)return 1;
    if(!m||!m->active)return 0;
    unsigned i=wm_find(m,p);
    if(i==WM_SLOTS){m->fault=1;return 0;}
    struct wm_slot s=m->slot[i];
    er_wipe(m->base+s.offset,s.span);m->used-=s.span;
    m->slot[i]=(struct wm_slot){0};return 1;
}
static inline void *wm_realloc(struct wm_arena *m,void *p,size_t n)
{
    if(!m||!m->active||m->fault)return NULL;
    if(!p)return wm_alloc(m,n);
    unsigned i=wm_find(m,p);
    if(i==WM_SLOTS){m->fault=1;return NULL;}
    if(!n){wm_free(m,p);return NULL;}
    struct wm_slot *s=&m->slot[i];
    if(n<=s->span){
        if(n<s->size)er_wipe((uint8_t *)p+n,s->span-n);
        else if(n>s->size)memset((uint8_t *)p+s->size,0,n-s->size);
        s->size=n;return p;
    }
    size_t old=s->size;
    void *q=wm_alloc(m,n);
    if(!q)return NULL;
    memcpy(q,p,old);wm_free(m,p);return q;
}
/* Owner must retire all callbacks before end. Outstanding allocation
 * is a fault: wipe but quarantine, never treat it as a clean restart. */
static inline int wm_end(struct wm_arena *m,int retired)
{
    if(!m||!m->active||retired!=1)return 0;
    int ok=!m->used&&!m->fault;
    er_wipe(m->base,m->capacity);
    memset(m->slot,0,sizeof m->slot);m->used=0;m->active=0;
    m->fault=!ok;return ok;
}
#endif
