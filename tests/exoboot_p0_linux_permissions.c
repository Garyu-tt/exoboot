/* SPDX-License-Identifier: GPL-2.0-only */
#define _DEFAULT_SOURCE
#include <unistd.h>
#include "exoboot_p0_linux_permissions.h"
#define CHECK(x) do {if(!(x)){fprintf(stderr,"line %d\n",__LINE__);return 1;}}while(0)
int main(void){
    long n=sysconf(_SC_PAGESIZE);CHECK(n>0);
    const int rw=PROT_READ|PROT_WRITE,rx=PROT_READ|PROT_EXEC;
    void *p=mmap(NULL,(size_t)n,rw,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    CHECK(p!=MAP_FAILED);
    for(unsigned i=0;i<64;i++){
        CHECK(p0_linux_has_perm(p,(size_t)n,rw));
        CHECK(!p0_linux_change(p,(size_t)n,rx,rw));
        CHECK(!p0_linux_change(p,(size_t)n,rw,rw|PROT_EXEC));
        CHECK(p0_linux_change(p,(size_t)n,rw,rx));
        CHECK(!p0_linux_has_perm(p,(size_t)n,rw));
        CHECK(p0_linux_change(p,(size_t)n,rx,rw));
    }
    CHECK(!munmap(p,(size_t)n));
    puts("Linux VMA: 128 transitions, 128 invalid requests refused PASS");
    return 0;
}
