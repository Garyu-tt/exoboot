/* SPDX-License-Identifier: GPL-2.0-only */
#define _DEFAULT_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if defined(_WIN32) || defined(__CYGWIN__)
#include <windows.h>
#else
#include <sys/mman.h>
#include <sys/wait.h>
#include <sys/resource.h>
#include <signal.h>
#include <unistd.h>
#endif
#include "../exoboot/core/p0_prepared_image.h"
#define CHECK(x) do {if(!(x)){fprintf(stderr,"line %d\n",__LINE__);return 1;}}while(0)
static struct p0_prepared_image prep;
static uint8_t compact[1024*1024];
enum map_prot { MAP_NONE, MAP_RW, MAP_R, MAP_RX };
#if defined(_WIN32) || defined(__CYGWIN__)
static DWORD win_prot(enum map_prot p){
    switch(p){case MAP_RW:return PAGE_READWRITE;case MAP_R:return PAGE_READONLY;
        case MAP_RX:return PAGE_EXECUTE_READ;default:return PAGE_NOACCESS;}
}
static int host_page_ok(void){SYSTEM_INFO s;GetSystemInfo(&s);return s.dwPageSize==4096;}
static uint8_t *reserve(size_t n){return VirtualAlloc(NULL,n,MEM_RESERVE|MEM_COMMIT,PAGE_NOACCESS);}
static int protect(uint8_t *p,size_t n,enum map_prot perm){
    DWORD previous;return VirtualProtect(p,n,win_prot(perm),&previous)!=0;
}
static int check_access(uint8_t *p,enum map_prot perm){
    MEMORY_BASIC_INFORMATION m;
    return VirtualQuery(p,&m,sizeof m)==sizeof m&&m.State==MEM_COMMIT&&m.Protect==win_prot(perm);
}
static int release(uint8_t *p,size_t n){(void)n;return VirtualFree(p,0,MEM_RELEASE)!=0;}
#else
static int host_page_ok(void){return sysconf(_SC_PAGESIZE)==4096;}
static uint8_t *reserve(size_t n){
    void *p=mmap(NULL,n,PROT_NONE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    return p==MAP_FAILED?NULL:p;
}
static int protect(uint8_t *p,size_t n,enum map_prot perm){
    int flags=perm==MAP_NONE?PROT_NONE:perm==MAP_RW?PROT_READ|PROT_WRITE:
        perm==MAP_RX?PROT_READ|PROT_EXEC:PROT_READ;
    return mprotect(p,n,flags)==0;
}
/* Run potentially faulting byte accesses only in disposable children.
 * No machine code from the image is executed. */
static int access_ok(volatile uint8_t *p,int wr,int allowed){
    pid_t child=fork();
    if(child<0)return 0;
    if(child==0){
        signal(SIGSEGV,SIG_DFL);signal(SIGBUS,SIG_DFL);
        struct rlimit limit={0,0};(void)setrlimit(RLIMIT_CORE,&limit);
        uint8_t v=*p;
        if(wr)*p=v;
        _exit(0);
    }
    int st=0;
    if(waitpid(child,&st,0)!=child)return 0;
    return allowed?(WIFEXITED(st)&&WEXITSTATUS(st)==0):
        (WIFSIGNALED(st)&&(WTERMSIG(st)==SIGSEGV||WTERMSIG(st)==SIGBUS));
}
static int check_access(uint8_t *p,enum map_prot perm){
    return access_ok(p,0,perm!=MAP_NONE)&&access_ok(p,1,perm==MAP_RW);
}
static int release(uint8_t *p,size_t n){return munmap(p,n)==0;}
#endif
int main(int argc,char **argv){
    CHECK(argc==2);
    CHECK(host_page_ok());
    FILE *f=fopen(argv[1],"rb");CHECK(f);
    CHECK(!fseek(f,0,SEEK_END));long size=ftell(f);
    CHECK(size>0&&size<=16*1024*1024);CHECK(!fseek(f,0,SEEK_SET));
    uint8_t *elf=malloc((size_t)size);CHECK(elf);
    CHECK(fread(elf,1,(size_t)size,f)==(size_t)size);CHECK(!fclose(f));
    const struct exo_p0_span va={0x100000,0x100000},back={0x20000000,sizeof compact};
    const struct exo_p0_span pool={0x30000000,16*4096};
    CHECK(p0_prepare_image(elf,(size_t)size,va,back,pool,
        (struct exo_p0_rw_request){128,16},8192,compact,sizeof compact,&prep));
    free(elf);
    size_t len=(size_t)va.length;
    uint8_t *arena=reserve(len);
    CHECK(arena);
    unsigned checks=0;
    for(unsigned i=0;i<P0_REGION_COUNT;i++){
        const struct p0_region_plan *r=&prep.layout.region[i];
        uint8_t *dst=arena+(size_t)(r->va.base-va.base);
        size_t bytes=(size_t)r->va.length;
        if(i==P0_GUARD)continue;
        CHECK(protect(dst,bytes,MAP_RW));
        const uint8_t *src=compact+(size_t)(r->backing.base-back.base);
        memcpy(dst,src,bytes);CHECK(!memcmp(dst,src,bytes));
        /* Generated code remains non-executable until generation.
         * Do not create a second writable alias of the code pages. */
        enum map_prot prot=i==P0_CODE?MAP_RX:i==P0_RODATA?MAP_R:MAP_RW;
        CHECK(protect(dst,bytes,prot));
    }
    for(unsigned i=0;i<P0_REGION_COUNT;i++){
        const struct p0_region_plan *r=&prep.layout.region[i];
        uint8_t *dst=arena+(size_t)(r->va.base-va.base);
        size_t bytes=(size_t)r->va.length;
        for(unsigned end=0;end<2;end++){
            uint8_t *p=dst+(end?bytes-1:0);
            enum map_prot perm=i==P0_GUARD?MAP_NONE:i==P0_CODE?MAP_RX:i==P0_RODATA?MAP_R:MAP_RW;
            CHECK(check_access(p,perm));++checks;
        }
    }
    uint64_t gap=prep.layout.region[P0_CODE].va.base+prep.layout.region[P0_CODE].va.length;
    if(gap<prep.layout.region[P0_RODATA].va.base){
        CHECK(check_access(arena+(size_t)(gap-va.base),MAP_NONE));++checks;
    }
    CHECK(release(arena,len));
    printf("Host mapping: %u OS page-protection checks, compact image mapped, no execution PASS\n",checks);
    return 0;
}
