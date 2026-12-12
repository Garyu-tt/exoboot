/* SPDX-License-Identifier: GPL-2.0-only */
/* Upstream 2.11 timer ABI subset, using Exoboot cooperative runtime.
 * UTC is explicitly supplied by a trusted supervisor, never inferred
 * from a boot-relative counter. */
#include "utils/includes.h"
#include "utils/common.h"
#include "utils/eloop.h"
#include <limits.h>
#include "wlan_runtime.h"
#include "wlan_supplicant_time.h"
static struct wr_loop loop;
static uint64_t wall_us,wall_anchor;
static unsigned wall_valid;
int wso_begin(void)
{
    if(!wr_begin(&loop))return 0;
    wall_us=wall_anchor=0;wall_valid=0;return 1;
}
int wso_wall_set(uint64_t sec,unsigned usec)
{
    /* No signed-long overflow on the 32-bit upstream ABI. No replacement
     * within a scope: a clock adjustment requires fresh qualification. */
    if(!loop.active||loop.fault||loop.busy||wall_valid||
       sec<946684800u||sec>2147483647u||usec>=1000000u)return 0;
    wall_us=sec*1000000u+usec;wall_anchor=loop.now;wall_valid=1;return 1;
}
int os_get_time(struct os_time *t)
{
    if(!t)return -1;
    *t=(struct os_time){0};
    if(!loop.active||loop.fault||!wall_valid||loop.now<wall_anchor)return -1;
    uint64_t elapsed=loop.now-wall_anchor;
    if(elapsed>UINT64_MAX-wall_us)return -1;
    uint64_t us=wall_us+elapsed;
    if(us/1000000u>2147483647u)return -1;
    t->sec=(long)(us/1000000u);t->usec=(long)(us%1000000u);return 0;
}
int wso_end(void){return wr_end(&loop);}
int wso_faulted(void){return loop.fault!=0;}
int wso_active(void){return loop.active!=0;}
int wso_dispatch(unsigned budget){return wr_dispatch(&loop,budget);}
int wso_advance(uint64_t now,unsigned budget)
{return wr_time(&loop,now)?wr_dispatch(&loop,budget):-1;}
int wso_poll_counter(uint32_t raw,int continuous,unsigned budget)
{return wr_sample32(&loop,raw,continuous)?wr_dispatch(&loop,budget):-1;}
int wso_next_due(uint64_t *due)
{
    if(!due||!loop.active||loop.fault||loop.busy)return 0;
    unsigned i=wr_first(&loop);if(i==WR_SLOTS)return 0;
    *due=loop.timers[i].due;return 1;
}
int os_get_reltime(struct os_reltime *t)
{
    if(!t)return -1;
    *t=(struct os_reltime){0};
    if(!loop.active||loop.fault||loop.now/1000000>LONG_MAX)return -1;
    t->sec=(long)(loop.now/1000000);t->usec=(long)(loop.now%1000000);return 0;
}
int eloop_register_timeout(unsigned s,unsigned u,eloop_timeout_handler h,void *a,void *b)
{return wr_add(&loop,(uint64_t)s*1000000+u,h,a,b)?0:-1;}
int eloop_cancel_timeout(eloop_timeout_handler h,void *a,void *b)
{return (int)wr_cancel(&loop,h,a,b,ELOOP_ALL_CTX);}
int eloop_deplete_timeout(unsigned s,unsigned u,eloop_timeout_handler h,void *a,void *b)
{return wr_deplete(&loop,(uint64_t)s*1000000+u,h,a,b);}
