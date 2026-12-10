/* SPDX-License-Identifier: GPL-2.0-only */
#define _POSIX_C_SOURCE 200809L
#include "../exoboot/remote/meapi_probe.h"
#include "../exoboot/remote/meapi_probe_a64.h"
#include <stdatomic.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <signal.h>
#include <time.h>
struct shared {
    _Alignas(128) _Atomic uint32_t words[MI_WORDS];
    struct meapi_probe_report report;
};
#ifndef __aarch64__
static uint32_t load(void *ctx,unsigned i){return atomic_load(&((struct shared*)ctx)->words[i]);}
static void store(void *ctx,unsigned i,uint32_t v){atomic_store(&((struct shared*)ctx)->words[i],v);}
#endif
static uint32_t clock_ms(void *ctx){
    (void)ctx;struct timespec t;assert(!clock_gettime(CLOCK_MONOTONIC,&t));
    return (uint32_t)((uint64_t)t.tv_sec*1000+t.tv_nsec/1000000);
}
static struct shared *map(int fd){
    void *p=mmap(NULL,sizeof(struct shared),PROT_READ|PROT_WRITE,MAP_SHARED,fd,0);
    assert(p!=MAP_FAILED);return p;
}
#ifdef __aarch64__
int main(int argc,char **argv){
    assert(argc==2);int fd=open(argv[1],O_RDWR);assert(fd>=0);
    struct shared *s=map(fd);close(fd);
#ifdef MEAPI_RAW_IMAGE
    const char *image=getenv("MEAPI_RAW_IMAGE");
    assert(image);
    int image_fd=open(image,O_RDONLY);assert(image_fd>=0);
    off_t size=lseek(image_fd,0,SEEK_END);assert(size>0&&size<=8192);
    assert(lseek(image_fd,0,SEEK_SET)==0);
    void *code=mmap(NULL,(size_t)size,PROT_READ|PROT_WRITE,MAP_PRIVATE,image_fd,0);
    assert(code!=MAP_FAILED);close(image_fd);
    assert(!mprotect(code,(size_t)size,PROT_READ|PROT_EXEC));
    __builtin___clear_cache(code,(char*)code+size);
    typedef int (*entry_t)(volatile uint32_t*,uint32_t,uint32_t(*)(void*),void*,struct meapi_probe_report*);
    entry_t entry=(entry_t)code;
    printf("Raw A64 image mapped at %p (%ld bytes)\n",code,(long)size);
    int rc=entry((volatile uint32_t*)s->words,42,clock_ms,NULL,&s->report);
    munmap(code,(size_t)size);
#else
    int rc=meapi_a64_probe((volatile uint32_t*)s->words,42,clock_ms,NULL,&s->report);
#endif
    munmap(s,sizeof *s);return rc?1:0;
}
#else
int main(int argc,char **argv){
    assert(argc==3);
    char path[]="/tmp/meapi-r32-XXXXXX";int fd=mkstemp(path);assert(fd>=0);
    assert(!ftruncate(fd,sizeof(struct shared)));
    struct shared *s=map(fd);close(fd);
    for(unsigned i=0;i<MI_WORDS;i++)atomic_init(&s->words[i],0);
    assert(atomic_is_lock_free(&s->words[0]));
    struct meapi_ipc_bus b={s,load,store};assert(mi_init(&b,42));
    pid_t pid=fork();assert(pid>=0);
    if(!pid){execlp(argv[1],argv[1],argv[2],path,(char*)NULL);_exit(127);}
    uint32_t start=clock_ms(NULL);int status=0,exited=0,failed=0;unsigned completed=0;
    while((uint32_t)(clock_ms(NULL)-start)<18000){
        enum meapi_ipc_result rc=mi_service(&b,42,17,23);
        if(rc==MI_OK)completed++;
        else if(rc!=MI_WAIT){failed=1;break;}
        pid_t w=waitpid(pid,&status,WNOHANG);
        if(w==pid){exited=1;break;}
        if(w<0){failed=1;break;}
        struct timespec delay={0,100000};nanosleep(&delay,NULL);
    }
    if(!exited){kill(pid,SIGKILL);waitpid(pid,&status,0);failed=1;}
    if(!exited||!WIFEXITED(status)||WEXITSTATUS(status)||completed!=MP_COUNT||
       s->report.phase!=MP_DONE||s->report.completed!=MP_COUNT||!s->report.pause_delta||
       s->report.error)failed=1;
    printf("MEAPI A64 callable probe: %s, requests=%u, heartbeat_delta=%u, error=%u\n",
           failed?"FAIL":"PASS",completed,s->report.pause_delta,s->report.error);
    munmap(s,sizeof *s);unlink(path);return failed?1:0;
}
#endif
