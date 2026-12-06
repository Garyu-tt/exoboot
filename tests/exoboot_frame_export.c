/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../exoboot/remote/export.h"
struct state { unsigned calls,rows,fail; unsigned char received[24]; };
static int sink(void *ctx,const void *data,size_t n)
{
    struct state *s=ctx;struct exo_remote_frame f;struct exo_fb_chunk c;
    const unsigned char *p=data;
    if(s->fail && s->calls==s->fail)return -1;
    assert(!exo_remote_decode(p,n,&f)&&f.seq==s->calls);
    assert(!exo_fb_unpack(p+EXO_REMOTE_HEADER,f.length,&c)&&c.first_row==s->rows);
    memcpy(s->received+s->rows*c.row_bytes,p+EXO_REMOTE_HEADER+EXO_FB_META,c.rows*c.row_bytes);
    s->calls++;s->rows+=c.rows;return 0;
}
int main(void)
{
    unsigned char pixels[24],buf[EXO_REMOTE_HEADER+EXO_FB_META+8];
    for(unsigned i=0;i<sizeof pixels;i++)pixels[i]=(unsigned char)i;
    struct exo_fb_view v={pixels,sizeof pixels,8,2,3,EXO_FB_XRGB8888_LE};
    struct state s={0};
    assert(!exo_frame_export(&v,5,buf,sizeof buf,sink,&s)&&s.calls==3&&s.rows==3);
    assert(!memcmp(s.received,pixels,sizeof pixels));
    s=(struct state){0};s.fail=1;
    assert(exo_frame_export(&v,5,buf,sizeof buf,sink,&s)==-1&&s.calls==1);
    s=(struct state){0};assert(exo_frame_export(&v,5,buf,sizeof buf-1,sink,&s)==-1&&!s.calls);
    v.capacity=23;assert(exo_frame_export(&v,5,buf,sizeof buf,sink,&s)==-1&&!s.calls);
    puts("Frame export sink PASS");return 0;
}
