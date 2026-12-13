#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <openssl/sha.h>

#include "../exoboot/core/sha256_stream.h"

enum { KERNEL_BYTES = 0x01088200 };
static const unsigned char kernel_sha[32] = {
    0xd5,0x40,0x85,0x0b,0xfb,0xf1,0xbe,0xba,
    0x3d,0xed,0x6b,0x29,0x65,0xb9,0xd0,0x24,
    0x9b,0x23,0xfb,0xcb,0x3e,0x90,0xe7,0xdc,
    0x08,0x45,0xac,0x7a,0xd8,0x6b,0xc8,0x61
};

struct mock {
    unsigned char *copy;
    uint32_t capacity,received,start_calls,update_calls,end_calls,oneshot_calls;
    unsigned fail_stage;
};

static int append(struct mock *m,const void *source,uint32_t size)
{
    if (!m || !source || size > m->capacity - m->received) return 1;
    memcpy(m->copy + m->received, source, size); m->received += size;
    return 0;
}
static int oneshot(void *opaque,void *hash,const void *source,uint32_t size)
{
    struct mock *m=opaque; ++m->oneshot_calls;
    if(m->fail_stage==1)return 1;
    return SHA256(source,size,hash)==hash?0:1;
}
static int start(void *opaque,void *hash,const void *source,uint32_t size)
{
    (void)hash;struct mock *m=opaque;++m->start_calls;
    if(m->fail_stage==2)return 1;
    assert(size==EXO_SHA256_STREAM_MAX_CHUNK);
    assert(!(size%EXO_SHA256_STREAM_BLOCK_BYTES));return append(m,source,size);
}
static int update(void *opaque,void *hash,const void *source,uint32_t size)
{
    (void)hash;struct mock *m=opaque;++m->update_calls;
    if(m->fail_stage==3)return 1;
    assert(size==EXO_SHA256_STREAM_MAX_CHUNK);
    assert(!(size%EXO_SHA256_STREAM_BLOCK_BYTES));return append(m,source,size);
}
static int end(void *opaque,void *hash,uint64_t total,const void *source,
    uint32_t size)
{
    struct mock *m=opaque;++m->end_calls;
    if(m->fail_stage==4)return 1;
    if(total!=m->capacity||append(m,source,size)||m->received!=total)return 1;
    return SHA256(m->copy,m->received,hash)==hash?0:1;
}

static void exercise(unsigned char *input,uint32_t size,
    const unsigned char *expected)
{
    struct mock m={.copy=malloc(size?size:1),.capacity=size};assert(m.copy);
    struct exo_sha256_stream_ops ops={oneshot,start,update,end,&m};
    unsigned char actual[32];
    assert(!exo_sha256_stream_memory(actual,input,size,&ops));
    assert(!memcmp(actual,expected,32));
    if(size<=EXO_SHA256_STREAM_MAX_CHUNK){
        assert(m.oneshot_calls==1&&!m.start_calls&&!m.update_calls&&!m.end_calls);
    }else{
        assert(!m.oneshot_calls&&m.start_calls==1&&m.end_calls==1);
        assert(m.update_calls==(size-1)/EXO_SHA256_STREAM_MAX_CHUNK-1);
        assert(m.received==size);
    }
    free(m.copy);
}

static void exercise_boundary(uint32_t size)
{
    unsigned char *input=calloc(size?size:1,1);assert(input);
    unsigned char expected[32];assert(SHA256(input,size,expected));
    exercise(input,size,expected);free(input);
}

static void exercise_failure(uint32_t size,unsigned fail_stage)
{
    unsigned char *input=calloc(size,1);assert(input);
    struct mock m={.copy=malloc(size),.capacity=size,.fail_stage=fail_stage};
    assert(m.copy);
    struct exo_sha256_stream_ops ops={oneshot,start,update,end,&m};
    unsigned char actual[32];
    assert(exo_sha256_stream_memory(actual,input,size,&ops)!=0);
    if(fail_stage==1)assert(m.oneshot_calls==1&&!m.start_calls&&
        !m.update_calls&&!m.end_calls);
    if(fail_stage==2)assert(m.start_calls==1&&!m.update_calls&&!m.end_calls);
    if(fail_stage==3)assert(m.start_calls==1&&m.update_calls==1&&!m.end_calls);
    if(fail_stage==4)assert(m.start_calls==1&&m.end_calls==1);
    free(m.copy);free(input);
}

int main(int argc,char **argv)
{
    /* The three fixed profile14 assets exercise both provider paths. */
    exercise_boundary(0x000000d1);
    exercise_boundary(0x00200000);
    exercise_boundary(EXO_SHA256_STREAM_MAX_CHUNK);
    exercise_boundary(EXO_SHA256_STREAM_MAX_CHUNK+1);
    exercise_boundary(2*EXO_SHA256_STREAM_MAX_CHUNK);
    exercise_boundary(2*EXO_SHA256_STREAM_MAX_CHUNK+1);
    exercise_failure(EXO_SHA256_STREAM_MAX_CHUNK,1);
    exercise_failure(EXO_SHA256_STREAM_MAX_CHUNK+1,2);
    exercise_failure(2*EXO_SHA256_STREAM_MAX_CHUNK+1,3);
    exercise_failure(EXO_SHA256_STREAM_MAX_CHUNK+1,4);

    unsigned char *synthetic=malloc(KERNEL_BYTES);assert(synthetic);
    for(uint32_t i=0;i<KERNEL_BYTES;i++)synthetic[i]=(unsigned char)(i*131u+17u);
    unsigned char expected[32];assert(SHA256(synthetic,KERNEL_BYTES,expected));
    exercise(synthetic,KERNEL_BYTES,expected);free(synthetic);

    if(argc==2){
        FILE *f=fopen(argv[1],"rb");assert(f);
        assert(!fseek(f,0,SEEK_END));long n=ftell(f);assert(n==KERNEL_BYTES);
        assert(!fseek(f,0,SEEK_SET));
        unsigned char *kernel=malloc(KERNEL_BYTES);assert(kernel);
        assert(fread(kernel,1,KERNEL_BYTES,f)==KERNEL_BYTES);assert(!fclose(f));
        exercise(kernel,KERNEL_BYTES,kernel_sha);free(kernel);
        puts("Linux direct exact 17334784-byte kernel streaming SHA256: PASS");
    }else{
        puts("Linux direct 17334784-byte streaming SHA256 plan: PASS");
    }
    return 0;
}
