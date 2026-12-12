/* SPDX-License-Identifier: GPL-2.0-only */
#include "../exoboot/arch/aarch64/p0_cache_sync.h"
int p0_cache_compile(void *p,size_t n){return p0_a64_sync_code(p,n);}
