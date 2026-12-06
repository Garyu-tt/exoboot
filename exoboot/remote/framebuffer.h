/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_FRAMEBUFFER_H
#define EXO_FRAMEBUFFER_H
#include "frame.h"
#include <string.h>
#define EXO_FB_META 28u
#define EXO_FB_MAX_DIM 4096u
enum exo_fb_format { EXO_FB_XRGB8888_LE=1, EXO_FB_RGB565_LE=2 };
struct exo_fb_view {
    const unsigned char *pixels;
    size_t capacity,stride;
    uint32_t width,height,format;
};
struct exo_fb_chunk {
    uint32_t frame_id,width,height,format,first_row,rows,row_bytes;
};
static inline unsigned exo_fb_bpp(uint32_t format)
{return format==EXO_FB_XRGB8888_LE?4:format==EXO_FB_RGB565_LE?2:0;}
static inline int exo_fb_meta_valid(const struct exo_fb_chunk *c)
{
    unsigned bpp=exo_fb_bpp(c->format);
    return bpp && c->width && c->height && c->width<=EXO_FB_MAX_DIM &&
        c->height<=EXO_FB_MAX_DIM && c->row_bytes==c->width*bpp &&
        c->rows && c->first_row<c->height && c->rows<=c->height-c->first_row &&
        c->rows<=(EXO_REMOTE_MAX_PAYLOAD-EXO_FB_META)/c->row_bytes;
}
/* Payload: seven little-endian u32 fields, followed by tightly packed rows.
 * Source must be a stable, CPU-visible snapshot with documented pixel format.
 * Destination must not alias source. No DMA/cache access or implicit capture.
 * Caller obtains local consent before any transmission. */
static inline size_t exo_fb_pack(const struct exo_fb_view *v,uint32_t frame_id,
    uint32_t first,uint32_t rows,void *dst,size_t cap)
{
    if(!v||!v->pixels||!dst)return 0;
    unsigned bpp=exo_fb_bpp(v->format);
    if(!bpp||!v->width||v->width>EXO_FB_MAX_DIM)return 0;
    struct exo_fb_chunk c={frame_id,v->width,v->height,v->format,first,rows,v->width*bpp};
    if(!exo_fb_meta_valid(&c)||v->stride<c.row_bytes||
        (size_t)(v->height-1)>(SIZE_MAX-c.row_bytes)/v->stride ||
        v->capacity<(size_t)(v->height-1)*v->stride+c.row_bytes)return 0;
    size_t bytes=EXO_FB_META+(size_t)c.rows*c.row_bytes;
    if(cap<bytes)return 0;
    unsigned char *p=dst;
    exo_remote_put32(p,c.frame_id);exo_remote_put32(p+4,c.width);
    exo_remote_put32(p+8,c.height);exo_remote_put32(p+12,c.format);
    exo_remote_put32(p+16,c.first_row);exo_remote_put32(p+20,c.rows);
    exo_remote_put32(p+24,c.row_bytes);
    for(uint32_t i=0;i<c.rows;i++)
        memcpy(p+EXO_FB_META+(size_t)i*c.row_bytes,
            v->pixels+(size_t)(first+i)*v->stride,c.row_bytes);
    return bytes;
}
static inline int exo_fb_unpack(const void *src,size_t n,struct exo_fb_chunk *out)
{
    if(!src||!out||n<EXO_FB_META||n>EXO_REMOTE_MAX_PAYLOAD)return -1;
    const unsigned char *p=src;
    struct exo_fb_chunk c={exo_remote_get32(p),exo_remote_get32(p+4),
        exo_remote_get32(p+8),exo_remote_get32(p+12),exo_remote_get32(p+16),
        exo_remote_get32(p+20),exo_remote_get32(p+24)};
    if(!exo_fb_meta_valid(&c)||n-EXO_FB_META!=(size_t)c.rows*c.row_bytes)return -1;
    *out=c;return 0;
}
#endif
