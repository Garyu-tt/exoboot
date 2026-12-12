/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../bdk/net/meapi_msgbuf_replay.h"
static unsigned calls;
static const uint8_t *expected;
static size_t expected_len;
static void consume(void *ctx,const struct mr_completion *c,const uint8_t *p,size_t n)
{
    (void)ctx;assert(p==expected&&n==expected_len&&c->length==n);calls++;
}
static void put16(uint8_t *p,unsigned v){p[0]=v;p[1]=v>>8;}
static void put32(uint8_t *p,uint32_t v){for(unsigned i=0;i<4;i++)p[i]=v>>(8*i);}
static void item(uint8_t *p,enum mr_ring ring,unsigned type,uint32_t id)
{
    memset(p,0,mr_stride(ring));p[0]=type;put32(p+4,id);
}
int main(void)
{
    unsigned cases=0;
    uint8_t bytes[8192]={0},msg[32];
    for(unsigned kind=MR_RESPONSE;kind<=MR_RECEIVED;kind++){
        enum mr_ring ring=kind==MR_SENT?MR_TX:kind==MR_RECEIVED?MR_RX:MR_CONTROL;
        unsigned type=kind==MR_SENT?0x10:kind==MR_RECEIVED?0x12:kind==MR_EVENT?0x0e:0x0c;
        item(msg,ring,type,42);
        unsigned len=kind==MR_SENT?0:kind==MR_EVENT?72:kind==MR_RECEIVED?60:20;
        unsigned off=kind==MR_EVENT||kind==MR_RECEIVED?8:0;
        if(ring==MR_CONTROL)put16(msg+12,len);
        if(ring==MR_RX)put16(msg+14,len);
        struct mr_completion c={0};assert(mr_decode(ring,msg,mr_stride(ring),8,&c));
        assert(c.kind==(enum mr_kind)kind&&c.length==len&&c.offset==off);
        for(unsigned cut=0;cut<mr_stride(ring);cut++){
            struct mr_completion old=c;
            assert(!mr_decode(ring,msg,cut,8,&c)&&!memcmp(&old,&c,sizeof c));cases++;
        }
        struct mr_replay r={0};assert(mr_begin(&r,1));
        const uint8_t *buf=kind==MR_SENT?NULL:bytes;
        size_t capacity=kind==MR_SENT?0:kind==MR_RECEIVED?2048:8192;
        assert(mr_expect(&r,1,(enum mr_kind)kind,42,buf,capacity));
        assert(!mr_expect(&r,1,(enum mr_kind)kind,42,buf,capacity));
        expected=buf?buf+off:NULL;expected_len=len;
        unsigned prior=calls;
        assert(mr_consume(&r,2,ring,msg,mr_stride(ring),8,consume,NULL)==MR_STALE);
        assert(mr_consume(&r,1,ring,msg,mr_stride(ring),8,consume,NULL)==MR_OK);
        assert(calls==prior+1&&!mr_expect(&r,1,(enum mr_kind)kind,42,buf,capacity));
        assert(mr_consume(&r,1,ring,msg,mr_stride(ring),8,consume,NULL)==MR_BAD);
        assert(r.fault&&calls==prior+1);cases++;
    }
    for(unsigned off=0;off<2048;off++){
        item(msg,MR_RX,0x12,1);put16(msg+14,60);put16(msg+16,off);
        struct mr_completion c;
        assert(mr_decode(MR_RX,msg,32,0,&c)==(off<=1988));cases++;
    }
    for(unsigned depth=2;depth<=32;depth++)for(unsigned start=0;start<depth;start++){
        uint8_t capture[32*16]={0};struct mr_replay r={0};assert(mr_begin(&r,1));
        unsigned end=(start+depth-1)%depth,read=start;
        for(unsigned j=0;j<depth-1;j++){
            unsigned index=(start+j)%depth;
            item(capture+16*index,MR_TX,0x10,index);
            assert(mr_expect(&r,1,MR_SENT,index,NULL,0));
        }
        expected=NULL;expected_len=0;unsigned prior=calls;
        assert(mr_drain(&r,1,MR_TX,capture,depth*16,depth,&read,end,0,0,consume,NULL)==MR_OK);
        assert(read==end&&calls-prior==depth-1);
        assert(mr_drain(&r,1,MR_TX,capture,depth*16,depth,&read,end,0,0,consume,NULL)==MR_EMPTY);cases++;
    }
    struct mr_replay r={0};assert(mr_begin(&r,1));
    uint8_t capture[3*16]={0};item(capture,MR_TX,0x10,1);item(capture+16,MR_TX,0x10,2);
    assert(mr_expect(&r,1,MR_SENT,1,NULL,0));
    unsigned read=0;assert(mr_drain(&r,1,MR_TX,capture,sizeof capture,3,&read,2,0,0,consume,NULL)==MR_BAD);
    assert(read==1&&r.fault);cases++;
    for(unsigned type=0;type<256;type++){
        item(msg,MR_CONTROL,type,1);put16(msg+12,72);
        struct mr_completion c;
        assert(mr_decode(MR_CONTROL,msg,24,0,&c)==(type==0x0c||type==0x0e));
        item(msg,MR_TX,type,1);
        assert(mr_decode(MR_TX,msg,16,0,&c)==(type==0x10));
        item(msg,MR_RX,type,1);put16(msg+14,60);
        assert(mr_decode(MR_RX,msg,32,0,&c)==(type==0x12));cases+=3;
    }
    for(unsigned len=0;len<=8193;len++){
        item(msg,MR_CONTROL,0x0e,1);put16(msg+12,len);
        struct mr_completion c;
        assert(mr_decode(MR_CONTROL,msg,24,8,&c)==(len>=72&&len<=8184));cases++;
    }
    struct mr_replay shortbuf={0};assert(mr_begin(&shortbuf,1));
    assert(mr_expect(&shortbuf,1,MR_EVENT,1,bytes,79));
    item(msg,MR_CONTROL,0x0e,1);put16(msg+12,72);
    unsigned prior=calls;
    assert(mr_consume(&shortbuf,1,MR_CONTROL,msg,24,8,consume,NULL)==MR_BAD);
    assert(shortbuf.fault&&calls==prior);cases++;
    struct mr_replay prefixed={0};assert(mr_begin(&prefixed,1));
    uint8_t padded[40]={0};item(padded+4,MR_TX,0x10,1);
    assert(mr_expect(&prefixed,1,MR_SENT,1,NULL,0));
    read=0;assert(mr_drain(&prefixed,1,MR_TX,padded,39,2,&read,1,4,0,consume,NULL)==MR_BAD&&read==0);
    assert(mr_drain(&prefixed,1,MR_TX,padded,sizeof padded,2,&read,1,4,0,consume,NULL)==MR_OK&&read==1);cases++;
    printf("MSGBUF immutable replay: %u cases PASS\n",cases);
}
