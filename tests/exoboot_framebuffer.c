/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../exoboot/remote/framebuffer.h"
int main(void)
{
    unsigned char pixels[3*16],wire[EXO_REMOTE_HEADER+EXO_FB_META+48];
    for(unsigned i=0;i<sizeof pixels;i++)pixels[i]=(unsigned char)i;
    struct exo_fb_view v={pixels,sizeof pixels,16,3,3,EXO_FB_XRGB8888_LE};
    struct exo_fb_chunk c={0};
    size_t n=exo_fb_pack(&v,42,1,2,wire+16,sizeof wire-16);
    assert(n==EXO_FB_META+24);
    assert(!memcmp(wire+16+EXO_FB_META,pixels+16,12));
    assert(!memcmp(wire+16+EXO_FB_META+12,pixels+32,12));
    struct exo_remote_frame f={EXO_REMOTE_FRAME_CHUNK,9,(uint32_t)n},g={0};
    assert(exo_remote_encode(wire,sizeof wire,&f)==0);
    assert(exo_remote_decode(wire,n+16,&g)==0);
    assert(exo_fb_unpack(wire+16,g.length,&c)==0&&c.frame_id==42&&c.first_row==1&&c.rows==2);
    assert(exo_fb_unpack(wire+16,n-1,&c)==-1&&c.frame_id==42);
    assert(exo_fb_pack(&v,1,2,2,wire,sizeof wire)==0);
    assert(exo_fb_pack(&v,1,0,0,wire,sizeof wire)==0);
    assert(exo_fb_pack(&v,1,0,1,wire,EXO_FB_META)==0);
    v.capacity=43;assert(exo_fb_pack(&v,1,0,1,wire,sizeof wire)==0);
    v.capacity=sizeof pixels;v.stride=SIZE_MAX;
    assert(exo_fb_pack(&v,1,0,1,wire,sizeof wire)==0);
    v.stride=16;v.format=EXO_FB_RGB565_LE;
    n=exo_fb_pack(&v,1,0,3,wire,sizeof wire);
    assert(n==EXO_FB_META+18&&exo_fb_unpack(wire,n,&c)==0&&c.row_bytes==6);
    exo_remote_put32(wire+24,7);assert(exo_fb_unpack(wire,n,&c)==-1);
    v.format=99;assert(exo_fb_pack(&v,1,0,1,wire,sizeof wire)==0);
    puts("Framebuffer row packets PASS");return 0;
}
