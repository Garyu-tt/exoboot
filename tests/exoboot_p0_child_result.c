/* SPDX-License-Identifier: GPL-2.0-only */
#define _DEFAULT_SOURCE
#include <stdio.h>
#include <sys/mman.h>
#include "exoboot_p0_child_result.h"
#define CHECK(x) do {if(!(x)){fprintf(stderr,"line %d\n",__LINE__);return 1;}}while(0)
static int probe(unsigned mode,volatile unsigned char *guard,enum p0_child_kind want,int detail){
    pid_t child=fork();
    if(child<0)return 0;
    if(!child){
        if(!p0_child_init(mode==6?1:3))_exit(99);
        switch(mode){
        case 0:_exit(0);
        case 1:_exit(17);
        case 2:{unsigned char v=*guard;(void)v;_exit(98);}
        case 3:raise(SIGILL);break;
        case 4:raise(SIGFPE);break;
        case 5:raise(SIGTERM);break;
        case 6:for(;;)pause();
        default:break;
        }
        _exit(98);
    }
    struct p0_child_result r=p0_child_wait(child);
    return r.kind==want&&(detail?r.detail==detail:
        (mode!=2||r.detail==SIGSEGV||r.detail==SIGBUS));
}
int main(void){
    long n=sysconf(_SC_PAGESIZE);CHECK(n>0);
    void *guard=mmap(0,(size_t)n,PROT_NONE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    CHECK(guard!=MAP_FAILED);
    CHECK(probe(0,guard,P0_CHILD_OK,0));
    CHECK(probe(1,guard,P0_CHILD_FAILED,17));
    CHECK(probe(2,guard,P0_CHILD_MEMORY,0));
    CHECK(probe(3,guard,P0_CHILD_INSTRUCTION,SIGILL));
    CHECK(probe(4,guard,P0_CHILD_ARITHMETIC,SIGFPE));
    CHECK(probe(5,guard,P0_CHILD_OTHER_SIGNAL,SIGTERM));
    CHECK(probe(6,guard,P0_CHILD_TIMEOUT,SIGALRM));
    CHECK(p0_child_wait(-1).kind==P0_CHILD_UNKNOWN);
    CHECK(!munmap(guard,(size_t)n));
    puts("Hosted child outcomes: normal, failure, guard fault, 3 injected signals, alarm and invalid PID PASS");
    return 0;
}
