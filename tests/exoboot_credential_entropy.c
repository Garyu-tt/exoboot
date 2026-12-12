/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/core/credential_entropy.h"
struct fixture {
    unsigned gates,delay,polls,starts,collects,checks,lose_at;
    unsigned start_fail,poll_fail,collect_fail,zero,pattern;
};
static unsigned evidence(void *ctx)
{
    struct fixture *f=ctx;
    return ++f->checks==f->lose_at?0:f->gates;
}
static int start(void *ctx)
{
    struct fixture *f=ctx;
    f->starts++;f->polls=0;return !f->start_fail;
}
static enum er_result poll(void *ctx)
{
    struct fixture *f=ctx;
    f->polls++;
    if(f->poll_fail)return ER_ERROR;
    return f->polls<=f->delay?ER_WAIT:ER_DONE;
}
static int collect(void *ctx,unsigned char out[16])
{
    struct fixture *f=ctx;
    assert(f->polls>f->delay&&!f->poll_fail);
    f->collects++;
    for(unsigned i=0;i<16;i++)out[i]=f->zero?0:(unsigned char)(i+f->pattern);
    return !f->collect_fail;
}
static const struct er_ops ops={start,poll,collect,evidence};
static void init(struct fixture *f,struct er_provider *p,unsigned budget)
{
    *f=(struct fixture){.gates=ER_ALL,.pattern=1};
    *p=(struct er_provider){.ops=&ops,.ctx=f,.budget=budget};
}
static void unchanged(const unsigned char out[16])
{for(unsigned i=0;i<16;i++)assert(out[i]==0xa5);}
int main(void)
{
    struct fixture f;struct er_provider p;
    unsigned char out[16];
    unsigned cases=0;
    for(unsigned gates=0;gates<32;gates++){
        init(&f,&p,4);f.gates=gates;memset(out,0xa5,16);
        assert(er_random(&p,out,16)==(gates==ER_ALL));
        if(gates!=ER_ALL){assert(!f.starts&&!f.collects&&p.state==ER_IDLE);unchanged(out);}
        cases++;
    }
    for(unsigned budget=1;budget<=ER_MAX_POLLS;budget++)
    for(unsigned delay=0;delay<=ER_MAX_POLLS;delay++){
        init(&f,&p,budget);f.delay=delay;memset(out,0xa5,16);
        int ok=delay<budget;
        assert(er_random(&p,out,16)==ok);
        assert(f.polls==(ok?delay+1:budget)&&f.collects==(unsigned)ok);
        assert(p.state==(ok?ER_IDLE:ER_FAULT));
        if(!ok){unchanged(out);assert(!er_random(&p,out,16)&&f.starts==1);}
        cases++;
    }
    for(unsigned mode=0;mode<4;mode++){
        init(&f,&p,4);memset(out,0xa5,16);
        f.start_fail=mode==0;f.poll_fail=mode==1;f.collect_fail=mode==2;f.zero=mode==3;
        assert(!er_random(&p,out,16)&&p.state==ER_FAULT);unchanged(out);
        assert(!er_random(&p,out,16)&&f.starts==1);cases++;
    }
    for(unsigned i=1;i<=6;i++){
        init(&f,&p,4);f.delay=2;f.lose_at=i;memset(out,0xa5,16);
        assert(!er_random(&p,out,16));unchanged(out);
        assert(p.state==(i==1?ER_IDLE:ER_FAULT));cases++;
    }
    init(&f,&p,4);assert(er_random(&p,out,16));f.pattern=2;
    assert(er_random(&p,out,16));memset(out,0xa5,16);
    assert(!er_random(&p,out,16)&&p.state==ER_FAULT);unchanged(out);cases++;
    init(&f,&p,4);p.state=ER_BUSY;assert(!er_random(&p,out,16)&&!f.starts);cases++;
    for(unsigned n=0;n<33;n++){
        if(n==16)continue;
        init(&f,&p,4);assert(!er_random(&p,out,n)&&!f.starts);cases++;
    }
    init(&f,&p,0);assert(!er_random(&p,out,16));p.budget=257;
    assert(!er_random(&p,out,16));assert(!er_random(NULL,out,16));
    assert(!er_random(&p,NULL,16)&&!f.starts);cases++;
    printf("Credential entropy contract: %u cases PASS\n",cases);
}
