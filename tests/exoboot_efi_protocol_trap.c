/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/core/efi_protocol_trap.h"
#include "../exoboot/core/efi_block_io.h"
#include "../exoboot/core/efi_pool_protocol.h"
#define BASE UINT64_C(0x100000)
#define BOOT UINT64_C(0x200000)
#define METHOD UINT64_C(0x210000)
#define SP (BASE+0x808)
static unsigned char ram[16*4096],bounce[2048];
static unsigned reads;
static int read_disk(void *ctx,uint64_t off,void *p,size_t n)
{(void)ctx;assert(off==2048&&n==2048);reads++;memset(p,0x5a,n);return 0;}
static uint64_t block_method(void *ctx,unsigned method,const uint64_t a[5])
{return exo_efi_block_dispatch(ctx,method,a);}
static void put(struct exo_efi_services *s,uint64_t p,uint64_t v)
{assert(!exo_efi_call_put(&s->memory,p,v,8));}
static uint64_t get(struct exo_efi_services *s,uint64_t p)
{uint64_t v;assert(!exo_efi_call_read64(&s->memory,p,&v));return v;}
int main(void)
{
    struct exo_gmem_region region={BASE,sizeof ram,ram,3};
    struct exo_gmem g={&region,1};struct exo_efi_memory m;struct exo_efi_services s;
    assert(!exo_efi_memory_init(&m,BASE,16)&&!exo_efi_allocate_at(&m,BASE,4,EXO_EFI_BOOT_DATA));
    assert(!exo_efi_services_init(&s,&m,&g,42));
    const struct exo_block_ops ops={read_disk,0,0};struct exo_block iso={&ops,0,8,2048,1};
    struct exo_media_bus bus={0};assert(!exo_media_attach(&bus,1,&iso));
    struct exo_efi_block_io d;assert(!exo_efi_block_init(&d,&bus,1,&g,&m,BASE+128,7,bounce,sizeof bounce,0));
    struct exo_efi_protocol_traps t={0};uint64_t methods[4];
    const unsigned arity[4]={2,5,5,1};
    for(unsigned i=0;i<4;i++){
        methods[i]=METHOD+i*16;
        assert(!exo_efi_method_add(&t,methods[i],i,arity[i],block_method,&d));
    }
    assert(exo_efi_method_add(&t,METHOD,0,2,block_method,&d)==-1);
    unsigned char iface[48],desc[32];assert(!exo_efi_block_tables(&d,BASE+256,methods,iface,48,desc,32));
    assert(!exo_gmem_write(&g,BASE+128,iface,48)&&!exo_gmem_write(&g,BASE+256,desc,32));
    assert(!exo_efi_protocol_add(&s,9,exo_efi_block_guid,BASE+128));
    memcpy(ram+512,exo_efi_block_guid,16);
    put(&s,SP,BASE+0x1000);
    struct exo_efi_amd64_regs r={BOOT+16*16,SP,99,9,BASE+512,BASE+544,0};
    assert(exo_efi_route_call(&t,BOOT,&g,&r,exo_efi_services_dispatch,&s)==1&&!r.rax);
    assert(get(&s,BASE+544)==BASE+128);
    uint64_t target=get(&s,get(&s,BASE+544)+24);
    assert(target==methods[1]);
    r=(struct exo_efi_amd64_regs){target,SP,99,BASE+128,7,1,2048};
    put(&s,SP+40,BASE+8192);
    assert(exo_efi_route_call(&t,BOOT,&g,&r,exo_efi_services_dispatch,&s)==1&&!r.rax);
    assert(reads==1&&ram[8192]==0x5a&&ram[10239]==0x5a&&r.rsp==SP+8);
    r.rip=target+1;r.rsp=SP;r.rax=99;
    assert(exo_efi_route_call(&t,BOOT,&g,&r,exo_efi_services_dispatch,&s)==-1&&r.rax==99&&reads==1);
    r.rip=target;put(&s,SP,METHOD);
    assert(exo_efi_route_call(&t,BOOT,&g,&r,exo_efi_services_dispatch,&s)==-1&&reads==1);
    put(&s,SP,BASE+0x1000);
    assert(!exo_efi_exit(&m,m.key));
    assert(exo_efi_route_call(&t,BOOT,&g,&r,exo_efi_services_dispatch,&s)==1&&r.rax==EXO_EFI_UNSUPPORTED&&reads==1);
    puts("EFI HandleProtocol -> method pointer -> Block I/O AMD64 dispatch PASS");return 0;
}
