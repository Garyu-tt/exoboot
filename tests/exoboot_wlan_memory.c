/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/core/wlan_memory.h"
static _Alignas(16) uint8_t storage[65536];
static void zero(const void *p,size_t n)
{
    const uint8_t *b=p;for(size_t i=0;i<n;i++)assert(!b[i]);
}
int main(void)
{
    unsigned cases=0;
    for(size_t n=1;n<=1024;n++){
        struct wm_arena m={0};
        memset(storage,0xa5,sizeof storage);
        assert(wm_begin(&m,storage,sizeof storage));
        size_t span=(n+15)&~(size_t)15;
        uint8_t *a=wm_alloc(&m,n),*b=wm_alloc(&m,16);
        assert(a==storage&&b==storage+span&&m.used==span+16);
        zero(a,span);memset(a,0x5a,n);
        uint8_t *q=wm_realloc(&m,a,n+32);
        assert(q&&q!=a&&q!=b);
        for(size_t i=0;i<n;i++)assert(q[i]==0x5a);
        zero(q+n,32);zero(a,span);
        assert(wm_realloc(&m,q,1)==q);
        assert(q[0]==0x5a);zero(q+1,n+31);
        assert(wm_free(&m,b)&&wm_free(&m,q)&&wm_end(&m,1));
        zero(storage,sizeof storage);cases++;
    }
    for(unsigned n=1;n<=WM_SLOTS;n++){
        struct wm_arena m={0};void *ptr[WM_SLOTS];
        assert(wm_begin(&m,storage,sizeof storage));
        for(unsigned i=0;i<n;i++)assert((ptr[i]=wm_alloc(&m,16))==storage+i*16);
        for(unsigned i=0;i<n;i+=2)assert(wm_free(&m,ptr[i]));
        for(unsigned i=0;i<n;i+=2)assert(wm_alloc(&m,16)==ptr[i]);
        if(n==WM_SLOTS)assert(!wm_alloc(&m,16)&&!m.fault);
        for(unsigned i=0;i<n;i++)assert(wm_free(&m,ptr[i]));
        assert(wm_end(&m,1));cases++;
    }
    struct wm_arena m={0};
    assert(!wm_begin(&m,storage+1,16)&&!wm_begin(&m,storage,17));
    assert(!wm_begin(&m,storage,WM_LIMIT+16));
    assert(!wm_begin(&m,&m,sizeof m));
    assert(wm_begin(&m,storage,64));cases++;
    uint8_t *a=wm_alloc(&m,32),*b=wm_alloc(&m,32);
    assert(a&&b);memset(a,0x7e,32);
    assert(!wm_realloc(&m,a,48)&&!wm_alloc(&m,SIZE_MAX));
    for(unsigned i=0;i<32;i++)assert(a[i]==0x7e);
    assert(!wm_end(&m,0)&&m.active);
    assert(wm_free(&m,a)&&wm_free(&m,b)&&wm_end(&m,1));cases++;
    assert(wm_begin(&m,storage,64));
    a=wm_alloc(&m,0);assert(a&&wm_free(&m,NULL));
    assert(!wm_realloc(&m,a,0)&&!m.used);
    assert(wm_end(&m,1));cases++;
    assert(wm_begin(&m,storage,64));a=wm_alloc(&m,16);
    assert(!wm_free(&m,a+1)&&m.fault&&!wm_alloc(&m,16));
    assert(wm_free(&m,a)&&!wm_end(&m,1)&&!wm_begin(&m,storage,64));cases++;
    m=(struct wm_arena){0};assert(wm_begin(&m,storage,64));
    a=wm_alloc(&m,16);memset(a,0xaa,16);
    assert(!wm_end(&m,1)&&m.fault&&!m.active);zero(storage,64);cases++;
    m=(struct wm_arena){0};assert(wm_begin(&m,storage,64));
    a=wm_alloc(&m,16);assert(wm_free(&m,a)&&!wm_free(&m,a)&&m.fault);
    assert(!wm_end(&m,1));cases++;
    printf("WLAN memory arena: %u cases PASS\n",cases);
}
