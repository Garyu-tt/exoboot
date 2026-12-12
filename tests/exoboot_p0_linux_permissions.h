/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_P0_LINUX_PERMISSIONS_H
#define EXOBOOT_P0_LINUX_PERMISSIONS_H
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
/* Process-owned Linux VMA checks only, not PTE readback. PROT_NONE
 * revokes access; it does not assert that a page has been unmapped.
 * Kernel owns TLB synchronization. Do not synthesize R130 receipts. */
static inline int p0_linux_has_perm(void *page,size_t n,int prot){
    if(!page||!n||n-1>UINTPTR_MAX-(uintptr_t)page)return 0;
    FILE *f=fopen("/proc/self/maps","r");
    if(!f)return 0;
    char line[512],perm[5],want[5]="---p";
    if(prot&PROT_READ)want[0]='r';
    if(prot&PROT_WRITE)want[1]='w';
    if(prot&PROT_EXEC)want[2]='x';
    unsigned long long lo,hi;
    int ok=0;
    while(fgets(line,sizeof line,f)){
        if(sscanf(line,"%llx-%llx %4s",&lo,&hi,perm)!=3)continue;
        if(lo<=(uintptr_t)page&&(uintptr_t)page<hi){
            ok=n<=hi-(uintptr_t)page&&!strcmp(perm,want);break;
        }
    }
    return fclose(f)==0&&ok;
}
static inline int p0_linux_change(void *page,size_t n,int before,int after){
    const int rw=PROT_READ|PROT_WRITE,rx=PROT_READ|PROT_EXEC;
    if(!((before==rw&&after==rx)||(before==rx&&after==rw))||
       !p0_linux_has_perm(page,n,before))return 0;
    if(mprotect(page,n,PROT_NONE)||!p0_linux_has_perm(page,n,PROT_NONE))return 0;
    return !mprotect(page,n,after)&&p0_linux_has_perm(page,n,after);
}
#endif
