/* SPDX-License-Identifier: GPL-2.0-only */
#define _DEFAULT_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#include "../exoboot/core/p0_prepared_image.h"
#include "skrillex/exoboot_p0_witness.h"
#include "skrillex/native_code.h"
#define CHECK(x) do {if(!(x)){fprintf(stderr,"line %d\n",__LINE__);return 1;}}while(0)
static struct p0_prepared_image prep;
static uint8_t compact[1024*1024];
struct run_context {unsigned calls,mode;};
typedef SkrP0WitnessStatus (*witness_fn)(SkrP0WitnessRunner,void *,
    SkrP0WitnessWorkspace *,SkrP0WitnessReceipt *);
static int runner(void *opaque,const uint8_t *code,size_t n,UsirMachine *machine){
    struct run_context *c=opaque;
    if(++c->calls!=1||!n||n>1024||n%4)return 0;
    if(c->mode==1)return 0;
    if(c->mode==2)return 1;
    SkrNativeCodeResult r;
    return skr_native_code_execute_machine(code,n,machine,&r)==SKR_NATIVE_CODE_OK&&
        r.executed&&r.machine_status==USIR_STATUS_OK;
}
static int test_child(witness_fn fn,SkrP0WitnessWorkspace *w,SkrP0WitnessReceipt *r,
                      struct run_context *c){
    alarm(5);
    for(unsigned mode=0;mode<3;mode++){
        memset(w,0xa5,sizeof *w);memset(r,0xa5,sizeof *r);
        *c=(struct run_context){0,mode};
        SkrP0WitnessStatus got=fn(runner,c,w,r);
        CHECK(c->calls==1);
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
    return 0;
}
/* Test only the exact locally linked, source-pinned CI artifact.
 * No arbitrary guest input, fixed hardware addresses, or firmware launch.
 * The mapping hint must be honored; never overwrite an existing mapping. */
int main(int argc,char **argv){
    CHECK(argc==3);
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
        8192,compact,sizeof compact,&prep));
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
            __builtin___clear_cache((char *)dst,(char *)dst+n);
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
    int status=0;CHECK(waitpid(child,&status,0)==child);
    CHECK(!munmap(arena,(size_t)va.length));
    CHECK(WIFEXITED(status)&&WEXITSTATUS(status)==0);
    puts("Mapped V2 witness: translated arithmetic, refusal and mismatch PASS");
    return 0;
}
