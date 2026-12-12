/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_MEAPI_WDT_EVIDENCE_H
#define EXO_MEAPI_WDT_EVIDENCE_H
#include <stdint.h>
enum wd_observation_reg { WD_OBS_PTV, WD_OBS_CONFIG };
struct wd_observation {uint32_t ptv,config;};
/* Only stable programmed register values, not timer ownership, current
 * counter state, delivered reset or physical recovery qualification. */
static inline int wd_observe(int (*read)(void *,enum wd_observation_reg,uint32_t *),
    void *ctx,struct wd_observation *out){
    struct wd_observation a,b;
    if(!read||!out||!read(ctx,WD_OBS_PTV,&a.ptv)||
       !read(ctx,WD_OBS_CONFIG,&a.config)||!read(ctx,WD_OBS_PTV,&b.ptv)||
       !read(ctx,WD_OBS_CONFIG,&b.config)||a.ptv!=b.ptv||a.config!=b.config||
       a.ptv==UINT32_MAX||a.config==UINT32_MAX)return 0;
    *out=a;return 1;
}
#endif
