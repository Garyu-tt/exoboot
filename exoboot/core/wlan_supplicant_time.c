/* SPDX-License-Identifier: GPL-2.0-only */
/* Upstream 2.11 timer ABI subset, using Exoboot cooperative runtime.
 * No POSIX sockets or fake wall time. A separate clock provider must
 * implement os_get_time; only relative monotonic time is exposed here. */
#include "utils/includes.h"
#include "utils/common.h"
#include "utils/eloop.h"
#include <limits.h>
#include "wlan_runtime.h"
#include "wlan_supplicant_time.h"
static struct wr_loop loop;
int wso_begin(void){return wr_begin(&loop);}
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
