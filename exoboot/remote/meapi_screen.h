/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef MEAPI_SCREEN_H
#define MEAPI_SCREEN_H
#include "meapi_mux.h"
enum { MS_INFO=0x100, MS_READ=0x101, MS_CAPTURE=0x102, MS_CAPTURE_LZ4=0x103, MS_CAPTURE_DELTA=0x104, MS_CAPTURE_DELTA2=0x105, MS_WIDTH=1280, MS_HEIGHT=720,
       MS_SIZE=MS_WIDTH*MS_HEIGHT*4, MS_CHUNK=MEAPI_MUX_PAYLOAD-12 };
/* Single provisioned snapshot, bound to a specific active link.
 * Only the caller owns and frees pixels. No arbitrary memory reads. */
struct meapi_screen {
    const uint8_t *pixels;
    uint32_t generation, offset, size;
};
static inline void ms_clear(struct meapi_screen *s){
    s->pixels=NULL;s->generation=s->offset=s->size=0;
}
static inline int ms_offer(struct meapi_screen *s,const void *pixels,size_t n,uint32_t gen){
    if(!pixels||n!=MS_SIZE||!gen||s->pixels)return 0;
    s->pixels=pixels;s->generation=gen;s->offset=0;s->size=(uint32_t)n;return 1;
}
static inline int ms_offer_encoded(struct meapi_screen *s,const void *pixels,size_t n,uint32_t gen){
    if(!pixels||!n||n>=MS_SIZE||!gen||s->pixels)return 0;
    s->pixels=pixels;s->generation=gen;s->offset=0;s->size=(uint32_t)n;return 1;
}
/* Return length of appended pixel data. Status uses existing ML codes
 * (OK=0, DENIED=2, BAD_REQUEST=3). */
static inline size_t ms_request(struct meapi_screen *s,uint32_t gen,
    const uint8_t *req,size_t n,uint8_t *out,uint32_t *st,uint32_t *a,uint32_t *b){
    *st=2;*a=*b=0;
    if(!s->pixels||s->generation!=gen)return 0;
    if(n<4){*st=3;return 0;}
    uint32_t op=exo_cmd_get(req);
    if(op==MS_INFO&&n==4){
        *st=0;*a=s->size;*b=(MS_WIDTH<<16)|MS_HEIGHT;return 0;
    }
    if(op!=MS_READ||n!=8||exo_cmd_get(req+4)!=s->offset||s->offset>=s->size){
        *st=3;return 0;
    }
    size_t count=s->size-s->offset;
    if(count>MS_CHUNK)count=MS_CHUNK;
    *st=0;*a=s->offset;*b=s->size;
    memcpy(out,s->pixels+s->offset,count);
    s->offset+=(uint32_t)count;
    if(s->offset==s->size)ms_clear(s);
    return count;
}
#endif
