/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_FRAME_EXPORT_H
#define EXO_FRAME_EXPORT_H
#include "framebuffer.h"
typedef int (*exo_frame_sink)(void *ctx,const void *data,size_t size);
/* Emit one complete snapshot as ordered EXR packets. Caller owns stable
 * pixels, aligned scratch, sink and consent. Stops on first sink failure;
 * partial output is possible. No retries or hardware side effects here. */
static inline int exo_frame_export(const struct exo_fb_view *v,uint32_t id,
    void *scratch,size_t cap,exo_frame_sink sink,void *ctx)
{
    if(!v||!scratch||!sink||!v->height||v->height>EXO_FB_MAX_DIM||
       !v->width||v->width>EXO_FB_MAX_DIM||
       cap<=EXO_REMOTE_HEADER+EXO_FB_META)return -1;
    unsigned bpp=exo_fb_bpp(v->format);
    if(!bpp)return -1;
    size_t row=(size_t)v->width*bpp;
    size_t payload_cap=cap-EXO_REMOTE_HEADER;
    if(payload_cap>EXO_REMOTE_MAX_PAYLOAD)payload_cap=EXO_REMOTE_MAX_PAYLOAD;
    size_t rows=(payload_cap-EXO_FB_META)/row;
    if(!rows)return -1;
    unsigned char *p=scratch;
    uint32_t seq=0;
    for(uint32_t first=0;first<v->height;){
        uint32_t count=(v->height-first<rows)?v->height-first:(uint32_t)rows;
        size_t n=exo_fb_pack(v,id,first,count,p+EXO_REMOTE_HEADER,payload_cap);
        if(!n)return -1;
        struct exo_remote_frame f={EXO_REMOTE_FRAME_CHUNK,seq++,(uint32_t)n};
        if(exo_remote_encode(p,cap,&f)||sink(ctx,p,n+EXO_REMOTE_HEADER))return -1;
        first+=count;
    }
    return 0;
}
#endif
