/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_EFI_GOP_BLT_H
#define EXO_EFI_GOP_BLT_H
#include "efi_gop.h"
enum exo_gop_blt_op {EXO_GOP_FILL,EXO_GOP_VIDEO_TO_BUFFER,
    EXO_GOP_BUFFER_TO_VIDEO,EXO_GOP_VIDEO_TO_VIDEO};
/* Full ten-argument EFI GOP Blt method. Caller supplies aligned host-only
 * scratch for one row (width*4 bytes). Stable serialized guest mappings.
 * Preflight every affected span before any writes. Buffer and framebuffer
 * may not alias (video-to-video has explicit overlap handling). */
static inline int exo_gop_rect(uint64_t x,uint64_t y,uint64_t w,uint64_t h,
    uint64_t width,uint64_t height)
{return w&&h&&x<width&&y<height&&w<=width-x&&h<=height-y;}
static inline uint64_t exo_gop_pixel(const struct exo_gop *g,uint64_t x,uint64_t y)
{return g->frame+(y*g->stride+x)*4;}
static inline int exo_gop_buffer_row(uint64_t base,uint64_t delta,uint64_t x,
    uint64_t y,size_t n,uint64_t *out)
{
    if(!base||x>UINT64_MAX/4||!delta||y>UINT64_MAX/delta)return -1;
    uint64_t col=x*4,row=y*delta;
    if(col>delta||n>delta-col||row>UINT64_MAX-col||
       row+col>UINT64_MAX-base)return -1;
    *out=base+row+col;
    return n>UINT64_MAX-*out?-1:0;
}
static inline uint64_t exo_gop_blt(struct exo_gop *g,const uint64_t a[10],
    void *scratch,size_t capacity)
{
    if(!g||!a||!g->services||g->services->memory.memory->exited)return EXO_EFI_UNSUPPORTED;
    uint64_t op=a[2],sx=a[3],sy=a[4],dx=a[5],dy=a[6],w=a[7],h=a[8],delta=a[9];
    if(a[0]!=g->interface||op>EXO_GOP_VIDEO_TO_VIDEO||!w||!h||
       w>g->width||h>g->height||!scratch||capacity<w*4)return EXO_EFI_INVALID;
    size_t n=(size_t)w*4;
    const struct exo_gmem *ram=g->services->memory.ram;
    unsigned src_video=op==EXO_GOP_VIDEO_TO_BUFFER||op==EXO_GOP_VIDEO_TO_VIDEO;
    unsigned dst_video=op!=EXO_GOP_VIDEO_TO_BUFFER;
    if((src_video&&!exo_gop_rect(sx,sy,w,h,g->width,g->height))||
       (dst_video&&!exo_gop_rect(dx,dy,w,h,g->width,g->height)))return EXO_EFI_INVALID;
    if(op==EXO_GOP_FILL){
        if(!a[1]||exo_gmem_span(ram,a[1],4,EXO_GMEM_READ))return EXO_EFI_INVALID;
    }
    if(!delta)delta=n;
    for(uint64_t j=0;j<h;j++){
        if(src_video&&exo_gmem_span(ram,exo_gop_pixel(g,sx,sy+j),n,EXO_GMEM_READ))
            return EXO_EFI_INVALID;
        if(dst_video&&exo_gmem_span(ram,exo_gop_pixel(g,dx,dy+j),n,EXO_GMEM_WRITE))
            return EXO_EFI_INVALID;
        if(op==EXO_GOP_BUFFER_TO_VIDEO||op==EXO_GOP_VIDEO_TO_BUFFER){
            uint64_t bx=src_video?dx:sx,by=src_video?dy:sy,p;
            if(by>UINT64_MAX-j||exo_gop_buffer_row(a[1],delta,bx,by+j,n,&p)||
               exo_efi_call_overlap(p,n,g->frame,g->bytes)||
               exo_gmem_span(ram,p,n,src_video?EXO_GMEM_WRITE:EXO_GMEM_READ))return EXO_EFI_INVALID;
        }
    }
    unsigned char *row=scratch;
    if(op==EXO_GOP_FILL){
        unsigned char px[4];if(exo_gmem_read(ram,a[1],px,4))return EXO_EFI_INVALID;
        for(size_t i=0;i<n;i+=4)memcpy(row+i,px,4);
    }
    for(uint64_t i=0;i<h;i++){
        uint64_t j=op==EXO_GOP_VIDEO_TO_VIDEO&&dy>sy?h-1-i:i;
        uint64_t from=0,to=0;
        if(src_video)from=exo_gop_pixel(g,sx,sy+j);
        else if(op==EXO_GOP_BUFFER_TO_VIDEO&&exo_gop_buffer_row(a[1],delta,sx,sy+j,n,&from))
            return EXO_EFI_INVALID;
        if(dst_video)to=exo_gop_pixel(g,dx,dy+j);
        else if(exo_gop_buffer_row(a[1],delta,dx,dy+j,n,&to))return EXO_EFI_INVALID;
        if(op!=EXO_GOP_FILL&&exo_gmem_read(ram,from,row,n))return EXO_EFI_INVALID;
        if(exo_gmem_write(ram,to,row,n))return EXO_EFI_INVALID;
    }
    return 0;
}
#endif
