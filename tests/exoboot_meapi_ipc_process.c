/* SPDX-License-Identifier: GPL-2.0-only */
#define _POSIX_C_SOURCE 200809L
#include "../exoboot/remote/meapi_ipc.h"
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
#include <errno.h>

struct shared {
    _Atomic uint32_t words[MI_WORDS];
    _Atomic uint32_t ready, paused, resume, done, count;
};
_Static_assert(sizeof(_Atomic uint32_t)==4,"32-bit bus");
static uint32_t load(void *ctx,unsigned i){
    return atomic_load_explicit(&((struct shared*)ctx)->words[i],memory_order_seq_cst);
}
static void store(void *ctx,unsigned i,uint32_t v){
    atomic_store_explicit(&((struct shared*)ctx)->words[i],v,memory_order_seq_cst);
}
static uint64_t now(void){
    struct timespec ts;assert(clock_gettime(CLOCK_MONOTONIC,&ts)==0);
    return (uint64_t)ts.tv_sec*1000+ts.tv_nsec/1000000;
}
static void idle(void){struct timespec t={0,100000};nanosleep(&t,NULL);}
static struct shared *map(int fd){
    void *p=mmap(NULL,sizeof(struct shared),PROT_READ|PROT_WRITE,MAP_SHARED,fd,0);
    assert(p!=MAP_FAILED);return p;
}
static int requester(const char *path){
    int fd=open(path,O_RDWR);assert(fd>=0);
    struct shared *s=map(fd);close(fd);
    struct meapi_ipc_bus b={s,load,store};
    struct meapi_ipc_peer p={0};
    assert(atomic_is_lock_free(&s->words[0]));
    assert(mi_attach(&p,&b,42));
    atomic_store(&s->ready,1);
    for(unsigned i=0;i<4096;i++){
        uint32_t op=(i&1)?EXO_STATUS:EXO_PING,a=0,v=0;
        assert(mi_submit(&p,&b,op)==MI_OK);
        uint64_t deadline=now()+5000;
        enum meapi_ipc_result rc;
        while((rc=mi_receive(&p,&b,&a,&v))==MI_WAIT){
            assert(now()<deadline);idle();
        }
        assert(rc==MI_OK);
        assert(a==(op==EXO_PING?1u:17u)&&v==(op==EXO_PING?3u:23u));
        atomic_store(&s->count,i+1);
        if(i==1023){
            atomic_store(&s->paused,1);
            deadline=now()+5000;
            while(!atomic_load(&s->resume)){assert(now()<deadline);idle();}
        }
    }
    atomic_store(&s->done,1);
    munmap(s,sizeof *s);
    return 0;
}
static int responder(const char *self,const char *emulator,const char *peer){
    char path[]="/tmp/meapi-r31-XXXXXX";
    int fd=mkstemp(path);assert(fd>=0);
    assert(ftruncate(fd,sizeof(struct shared))==0);
    struct shared *s=map(fd);close(fd);
    for(unsigned i=0;i<MI_WORDS;i++)atomic_init(&s->words[i],0);
    atomic_init(&s->ready,0);atomic_init(&s->paused,0);
    atomic_init(&s->resume,0);atomic_init(&s->done,0);atomic_init(&s->count,0);
    assert(atomic_is_lock_free(&s->words[0]));
    struct meapi_ipc_bus b={s,load,store};
    assert(mi_init(&b,42));
    pid_t pid=fork();assert(pid>=0);
    if(!pid){
        if(emulator)execlp(emulator,emulator,peer,"--peer",path,(char*)NULL);
        else execl(self,self,"--peer",path,(char*)NULL);
        _exit(127);
    }
    uint64_t deadline=now()+20000, pause_start=0;
    uint32_t before=0,delta=0;
    unsigned responses=0;
    int status=0, exited=0, failed=0;
    while(now()<deadline){
        enum meapi_ipc_result rc=mi_service(&b,42,17,23);
        if(rc==MI_OK)responses++;
        else if(rc!=MI_WAIT){failed=1;break;}
        if(atomic_load(&s->paused)&&!atomic_load(&s->resume)){
            if(!pause_start){pause_start=now();before=load(s,MI_HEARTBEAT);}
            if(now()-pause_start>=100){
                delta=load(s,MI_HEARTBEAT)-before;
                atomic_store(&s->resume,1);
            }
        }
        pid_t w=waitpid(pid,&status,WNOHANG);
        if(w==pid){exited=1;break;}
        if(w<0&&errno!=EINTR){failed=1;break;}
        idle();
    }
    if(!exited){kill(pid,SIGKILL);waitpid(pid,&status,0);failed=1;}
    unsigned count=atomic_load(&s->count);
    unsigned done=atomic_load(&s->done);
    uint32_t after=load(s,MI_HEARTBEAT);
    /* Responder must still progress after requester exits. */
    for(unsigned i=0;i<128;i++)if(mi_service(&b,42,17,23)!=MI_WAIT)failed=1;
    if(load(s,MI_HEARTBEAT)-after!=128)failed=1;
    if(!exited||!WIFEXITED(status)||WEXITSTATUS(status)||!done||
       count!=4096||responses!=4096||delta<10)failed=1;
    printf("MEAPI IPC processes: %s, responses=%u, peer_count=%u, heartbeat_while_paused=%u, heartbeat_after_exit=%u\n",
           failed?"FAIL":"PASS",responses,count,delta,load(s,MI_HEARTBEAT)-after);
    munmap(s,sizeof *s);unlink(path);return failed?1:0;
}
int main(int argc,char **argv){
    if(argc==3&&!strcmp(argv[1],"--peer"))return requester(argv[2]);
    if(argc==3)return responder(argv[0],argv[1],argv[2]);
    if(argc==1)return responder(argv[0],NULL,NULL);
    return 2;
}
