/* SPDX-License-Identifier: GPL-2.0-only */
#include "../exoboot/core/p0_buffer_runner.h"
enum p0_run_result buffer_compile(struct p0_runner *r,const struct p0_buffer_call *c,
    const uint8_t *code,size_t n,void *m){return p0_buffer_run(r,c,code,n,m);}
