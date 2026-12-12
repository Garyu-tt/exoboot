/* SPDX-License-Identifier: GPL-2.0-only */
#include "wlan_memory.h"
#include "wlan_supplicant_memory.h"
static struct wm_arena memory;
int wsm_begin(void *base,size_t n){return wm_begin(&memory,base,n);}
int wsm_end(int retired){return wm_end(&memory,retired);}
size_t wsm_peak(void){return memory.peak;}
int wsm_faulted(void){return memory.fault!=0;}
void *wsm_malloc(size_t n){return wm_alloc(&memory,n);}
void *wsm_realloc(void *p,size_t n){return wm_realloc(&memory,p,n);}
void wsm_free(void *p){wm_free(&memory,p);}
char *wsm_strdup(const char *s)
{
    if(!s)return NULL;
    size_t n=strlen(s);
    if(n>=WM_LIMIT)return NULL;
    char *p=wsm_malloc(n+1);if(p)memcpy(p,s,n+1);return p;
}
/* Upstream os.h declarations; all allocation and release paths must
 * use the same scope. No global libc/BDK malloc symbol replacement. */
void *os_zalloc(size_t n){return wsm_malloc(n);}
void *os_memdup(const void *src,size_t n)
{
    if(!src&&n)return NULL;
    void *p=wsm_malloc(n);if(p&&n)memcpy(p,src,n);return p;
}
