/* SPDX-License-Identifier: GPL-2.0-only */
#include <stdio.h>
#include "../exoboot/remote/framebuffer.h"
int main(void)
{
    const unsigned char pixels[]={0,0,255,0,0,255,0,0,0,0,0,0,255,0,0,0,255,255,255,0,0,0,0,0};
    struct exo_fb_view v={pixels,sizeof pixels,12,2,2,EXO_FB_XRGB8888_LE};
    unsigned char packet[128];
    for(unsigned i=0;i<2;i++){
        size_t n=exo_fb_pack(&v,42,i,1,packet+EXO_REMOTE_HEADER,sizeof packet-EXO_REMOTE_HEADER);
        struct exo_remote_frame f={EXO_REMOTE_FRAME_CHUNK,i,(uint32_t)n};
        if(!n||exo_remote_encode(packet,sizeof packet,&f)||fwrite(packet,1,n+EXO_REMOTE_HEADER,stdout)!=n+EXO_REMOTE_HEADER)return 1;
    }
    return 0;
}
