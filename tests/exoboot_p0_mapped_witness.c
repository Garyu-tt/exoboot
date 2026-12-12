/* SPDX-License-Identifier: GPL-2.0-only */
#define _DEFAULT_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#include "../exoboot/core/p0_prepared_image.h"
#include "../exoboot/core/p0_buffer_runner.h"
#include "../exoboot/core/p0_mmu_delta.h"
#include "exoboot_p0_linux_permissions.h"
#include "exoboot_p0_child_result.h"
#include "../exoboot/arch/aarch64/p0_cache_sync.h"
#include "../exoboot/arch/aarch64/p0_stack_call.h"
#include "skrillex/exoboot_p0_witness.h"

#define CHECK(x) do {if(!(x)){fprintf(stderr,"line %d\n",__LINE__);return 1;}}while(0)
static struct p0_prepared_image prep;
static uint8_t compact[1024*1024];
static struct p0_pt_image ready_snapshot,exec_snapshot;
static struct p0_pt_delta forward_delta,reverse_delta;
static struct p0_runner owned_runner;
struct run_context {unsigned calls,mode,executed; uintptr_t observed_sp;};
typedef SkrP0WitnessStatus (*witness_fn)(SkrP0WitnessRunner,void *,
    SkrP0WitnessWorkspace *,SkrP0WitnessReceipt *);
#if defined(__aarch64__) && defined(__linux__)
struct witness_call_args {
    witness_fn fn;SkrP0WitnessRunner callback;void *context;
    SkrP0WitnessWorkspace *workspace;SkrP0WitnessReceipt *receipt;
};
static uint32_t witness_on_stack(void *opaque){
    const struct witness_call_args *a=opaque;
    return (uint32_t)a->fn(a->callback,a->context,a->workspace,a->receipt);
}
#endif
static uintptr_t observed_sp(void){
#if defined(__aarch64__) && defined(__linux__)
    uintptr_t sp; __asm__ volatile("mov %0, sp":"=r"(sp)::"memory");return sp;
#else
    return 0;
#endif
}
static uint8_t *generated(void){
    return (void *)(uintptr_t)prep.layout.region[P0_GENERATED].va.base;
}
static size_t generated_size(void){
    return (size_t)prep.layout.region[P0_GENERATED].va.length;
}
static int native_perm(enum p0_buffer_perm perm){
    return PROT_READ|(perm==P0_BUFFER_RX?PROT_EXEC:PROT_WRITE);
}
static int has_code(void *ctx,uint8_t *dst,size_t n,enum p0_buffer_perm perm){
    (void)ctx;return p0_linux_has_perm(dst,n,native_perm(perm));
}
static int sync_code(void *ctx,uint8_t *dst,size_t n){
    (void)ctx;
#if defined(__aarch64__)
    return p0_a64_sync_code(dst,n);
#else
    __builtin___clear_cache((char *)dst,(char *)dst+n);
    return 1;
#endif
}
static int change_code(void *ctx,uint8_t *dst,size_t n,
    enum p0_buffer_perm before,enum p0_buffer_perm after){
    (void)ctx;
    const struct p0_pt_delta *d=before==P0_BUFFER_RW_NX?&forward_delta:&reverse_delta;
    if(d->va!=(uintptr_t)dst||n!=4096)return 0;
    return p0_linux_change(dst,n,native_perm(before),native_perm(after));
}
static int invoke_code(void *ctx,uint8_t *dst,void *machine){
    struct run_context *c=ctx;
    UsirStatus (*fn)(UsirMachine *);
    _Static_assert(sizeof fn==sizeof dst,"host pointer ABI");
    memcpy(&fn,&dst,sizeof fn);
    UsirStatus result=fn(machine);c->executed=1;
    return result==USIR_STATUS_OK;
}
static int runner(void *opaque,const uint8_t *code,size_t n,UsirMachine *machine){
    struct run_context *c=opaque;
    if(++c->calls!=1||!n||n>1024||n%4)return 0;
    if(c->mode==1)return 0;
    if(c->mode==2)return 1;
    const struct exo_p0_span stack=prep.layout.region[P0_STACK].va;
    c->observed_sp=observed_sp();
    if(c->observed_sp<stack.base||c->observed_sp-stack.base>=stack.length||
        (c->observed_sp&15))return 0;
    const struct p0_buffer_call call={generated(),generated_size(),c,
        {has_code,sync_code,change_code,invoke_code}};
    enum p0_run_result result=p0_buffer_run(&owned_runner,&call,code,n,machine);
    if(result==P0_RUN_UNCERTAIN)_exit(1);
    return result==P0_RUN_OK;
}
static int test_child(witness_fn fn,SkrP0WitnessWorkspace *w,SkrP0WitnessReceipt *r,
                      struct run_context *c){
    CHECK(p0_child_init(20));
    const struct exo_p0_span stack=prep.layout.region[P0_STACK].va;
    uint8_t *stack_bytes=(void *)(uintptr_t)stack.base;
    size_t peak[3]={0};
    CHECK(p0_linux_has_perm(generated(),generated_size(),PROT_READ|PROT_WRITE));
    CHECK(!p0_linux_change(generated(),generated_size(),PROT_READ|PROT_EXEC,PROT_READ|PROT_WRITE));
    CHECK(p0_linux_has_perm(generated(),generated_size(),PROT_READ|PROT_WRITE));
    for(unsigned cycle=0;cycle<32;cycle++)for(unsigned mode=0;mode<3;mode++){
        uint8_t fill=(uint8_t)(0xa5u^cycle);
        memset(stack_bytes,fill,(size_t)stack.length);
        memset(w,0xa5,sizeof *w);memset(r,0xa5,sizeof *r);
        *c=(struct run_context){.mode=mode};
        uintptr_t before=observed_sp();
#if defined(__aarch64__) && defined(__linux__)
        struct witness_call_args args={fn,runner,c,w,r};uint32_t status;
        CHECK(exo_p0_a64_stack_call(stack_bytes,(size_t)stack.length,witness_on_stack,&args,&status));
        SkrP0WitnessStatus got=(SkrP0WitnessStatus)status;
#else
        SkrP0WitnessStatus got=fn(runner,c,w,r);
#endif
        CHECK(before==observed_sp());
        CHECK(owned_runner.state==P0_RUN_IDLE);
        size_t untouched=0;
        while(untouched<stack.length&&stack_bytes[untouched]==fill)++untouched;
        /* Changed-byte extent is a lower bound, not a maximum SP depth. */
        size_t changed=(size_t)stack.length-untouched;
        if(changed>peak[mode])peak[mode]=changed;
        CHECK(untouched>=4096);

        CHECK(c->calls==1&&c->executed==(mode==0));
        CHECK(p0_linux_has_perm(generated(),generated_size(),PROT_READ|PROT_WRITE));
        for(size_t i=0;i<generated_size();i++)CHECK(generated()[i]==0);
        if(mode==0){
            CHECK(got==SKR_P0_WITNESS_OK);
            CHECK(r->guest_rax==UINT64_C(0x200000054)&&
                  r->guest_rcx==UINT64_C(0x10000002a)&&
                  r->next_pc==UINT64_C(0x10000400011));
        }else{
            CHECK(got==(mode==1?SKR_P0_WITNESS_RUN_REFUSED:SKR_P0_WITNESS_MISMATCH));
            CHECK(!r->guest_rax&&!r->guest_rcx&&!r->next_pc);
        }
    }
    CHECK(p0_linux_has_perm((void *)(uintptr_t)prep.layout.region[P0_GUARD].va.base,
        (size_t)prep.layout.region[P0_GUARD].va.length,PROT_NONE));
    printf("Persistent runner: 32 executions, 64 refusals/mismatches, stack changed-byte extent %zu/%zu/%zu bytes (lower bound)\n",
        peak[0],peak[1],peak[2]);
    CHECK(!fflush(stdout));
    return 0;
}
/* Test only the exact locally linked, source-pinned CI artifact.
 * No arbitrary guest input, fixed hardware addresses, or firmware launch.
 * The mapping hint must be honored; never overwrite an existing mapping. */
int main(int argc,char **argv){
    CHECK(argc==4);
    size_t stack_bytes=0;
    if(!strcmp(argv[3],"16k"))stack_bytes=16384;
    else if(!strcmp(argv[3],"64k"))stack_bytes=65536;
    CHECK(stack_bytes);
#if !defined(__aarch64__) || !defined(__linux__)
    fprintf(stderr,"ARM64 Linux required; no invocation\n");return 1;
#endif
    CHECK(sysconf(_SC_PAGESIZE)==4096);
    char *end=0;uint64_t symbol=strtoull(argv[2],&end,16);
    CHECK(end&&end!=argv[2]&&!*end&&!(symbol&3));
    FILE *f=fopen(argv[1],"rb");CHECK(f);
    CHECK(!fseek(f,0,SEEK_END));long size=ftell(f);
    CHECK(size>0&&size<=16*1024*1024&&!fseek(f,0,SEEK_SET));
    uint8_t *elf=malloc((size_t)size);CHECK(elf);
    CHECK(fread(elf,1,(size_t)size,f)==(size_t)size&&!fclose(f));
    const struct exo_p0_span va={0x100000,0x100000},back={0x20000000,sizeof compact};
    const struct exo_p0_span pool={0x30000000,16*4096};
    struct exo_p0_elf_plan ep;
    CHECK(exo_p0_elf_plan(elf,(size_t)size,va,4096,&ep));
    CHECK(symbol>=ep.segment[0].mapped.base&&
        symbol-ep.segment[0].mapped.base<ep.segment[0].bytes);
    CHECK(p0_prepare_image(elf,(size_t)size,va,back,pool,
        (struct exo_p0_rw_request){sizeof(struct run_context),_Alignof(struct run_context)},
        stack_bytes,compact,sizeof compact,&prep));
    CHECK(prep.layout.region[P0_STACK].va.length==stack_bytes);
    CHECK(prep.layout.region[P0_GUARD].va.length==4096);
    printf("Hosted profile: stack=%zu backing=%llu table_bytes=%u guard=4096\n",
        stack_bytes,(unsigned long long)prep.layout.backing_used,prep.tables.used*4096u);
    CHECK(!fflush(stdout));
    CHECK(p0_pt_build(&prep.layout,pool,P0_PT_READY,&ready_snapshot));
    CHECK(p0_pt_build(&prep.layout,pool,P0_PT_EXECUTING,&exec_snapshot));
    CHECK(p0_pt_plan_delta(&prep.layout,pool,P0_PT_READY,P0_PT_EXECUTING,
        &ready_snapshot,&exec_snapshot,&forward_delta));
    CHECK(p0_pt_plan_delta(&prep.layout,pool,P0_PT_EXECUTING,P0_PT_READY,
        &exec_snapshot,&ready_snapshot,&reverse_delta));
    free(elf);
    uint8_t *arena=mmap((void *)(uintptr_t)va.base,(size_t)va.length,PROT_NONE,
        MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    CHECK(arena!=MAP_FAILED);
    if((uintptr_t)arena!=va.base){munmap(arena,(size_t)va.length);return 1;}
    for(unsigned i=0;i<P0_REGION_COUNT;i++){
        const struct p0_region_plan *r=&prep.layout.region[i];
        if(i==P0_GUARD)continue;
        uint8_t *dst=arena+(r->va.base-va.base);size_t n=(size_t)r->va.length;
        CHECK(!mprotect(dst,n,PROT_READ|PROT_WRITE));
        memcpy(dst,compact+(r->backing.base-back.base),n);
        if(i==P0_CODE){
#if defined(__aarch64__)
            CHECK(p0_a64_sync_code(dst,n));
#else
            __builtin___clear_cache((char *)dst,(char *)dst+n);
#endif
            CHECK(!mprotect(dst,n,PROT_READ|PROT_EXEC));
        }else if(i==P0_RODATA)CHECK(!mprotect(dst,n,PROT_READ));
    }
    void *entry=(void *)(uintptr_t)symbol;
    witness_fn fn;_Static_assert(sizeof fn==sizeof entry,"pointer ABI");
    memcpy(&fn,&entry,sizeof fn);
    SkrP0WitnessWorkspace *w=(void *)(uintptr_t)prep.layout.call.workspace.base;
    SkrP0WitnessReceipt *r=(void *)(uintptr_t)prep.layout.call.receipt.base;
    struct run_context *c=(void *)(uintptr_t)prep.layout.call.context.base;
    pid_t child=fork();CHECK(child>=0);
    if(!child)_exit(test_child(fn,w,r,c));
    struct p0_child_result outcome=p0_child_wait(child);
    CHECK(!munmap(arena,(size_t)va.length));
    if(outcome.kind!=P0_CHILD_OK){
        fprintf(stderr,"Mapped witness child outcome kind=%u detail=%d\n",
            (unsigned)outcome.kind,outcome.detail);return 1;
    }
    puts("Mapped V2 witness: audited delta VA, Linux VMA transitions, alternate stack, arithmetic and refusals PASS");
    return 0;
}
