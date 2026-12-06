/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../exoboot/core/trace.h"
#include "../exoboot/remote/frame.h"
int main(void)
{
    struct exo_trace t={0};
    unsigned char wire[EXO_REMOTE_HEADER+EXO_TRACE_WIRE_HEADER+EXO_TRACE_CAP*EXO_TRACE_WIRE_RECORD];
    assert(exo_trace_export(&t,wire,sizeof wire)==16);
    assert(exo_trace_append(&t,0,0,0)==-1);
    for(unsigned i=0;i<100;i++)assert(exo_trace_append(&t,100+i,EXO_TRACE_HANDOFF,i)==0);
    assert(t.count==64 && t.next==100);
    assert(exo_trace_at(&t,0)->seq==36 && exo_trace_at(&t,63)->seq==99);
    assert(exo_trace_at(&t,64)==NULL);
    memset(wire,0xab,sizeof wire);
    assert(exo_trace_export(&t,wire,15)==0 && wire[0]==0xab);
    size_t n=exo_trace_export(&t,wire+EXO_REMOTE_HEADER,sizeof wire-EXO_REMOTE_HEADER);
    assert(n==1552 && !memcmp(wire+16,"EXTR",4));
    assert(wire[32]==36 && wire[40]==136);
    struct exo_remote_frame f={EXO_REMOTE_TRACE,0x12345678,(uint32_t)n},g={0};
    assert(exo_remote_encode(wire,sizeof wire,&f)==0);
    assert(exo_remote_decode(wire,n+16,&g)==0 && g.seq==f.seq && g.length==n);
    assert(exo_remote_decode(wire,n+15,&g)==-1 && g.seq==f.seq);
    assert(exo_remote_decode(wire,15,&g)==-1);
    wire[3]=2;assert(exo_remote_decode(wire,n+16,&g)==-1);wire[3]=1;
    exo_remote_put32(wire+4,99);assert(exo_remote_decode(wire,n+16,&g)==-1);
    f=(struct exo_remote_frame){EXO_REMOTE_FRAME_CHUNK,0,65537};
    assert(exo_remote_encode(wire,sizeof wire,&f)==-1);
    f=(struct exo_remote_frame){EXO_REMOTE_HELLO,1,0};
    assert(exo_remote_encode(wire,16,&f)==0 && exo_remote_decode(wire,16,&g)==0);
    assert(exo_remote_decode(wire,17,&g)==-1);
    t.next=UINT64_MAX;assert(exo_trace_append(&t,0,EXO_TRACE_START,0)==-1);
    puts("Trace ring and outbound framing PASS");return 0;
}
