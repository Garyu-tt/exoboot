/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_MEAPI_UPHY_CLOCK_H
#define EXO_MEAPI_UPHY_CLOCK_H
#include "meapi_pcie_resource.h"
/* B01 CAR register PEX_SATA_USB_RX_BYP is repurposed as the
 * UPHY management divider and gate. Switchroot clk-tegra210b01.c,
 * blob 961d1f85fd27e9e0eb1ca74af8456fee50a282b4. */
#define UB_MGMT_CAR_OFFSET 0x6d0u
#define UB_MGMT_GATE (1u<<8)
struct ub_clock_evidence {struct pr_snapshot resource;uint32_t raw;};
static inline int ub_clock_capture(int (*snapshot)(void *,struct pr_snapshot *),
    int (*read)(void *,uint32_t *),void *ctx,struct ub_clock_evidence *out)
{
    struct pr_snapshot a,b,c;uint32_t x,y;
    if(!snapshot||!read||!out||!snapshot(ctx,&a)||a.chip!=2||(a.flags&~255u)||
       !read(ctx,&x)||x==UINT32_MAX||!snapshot(ctx,&b)||a.chip!=b.chip||a.flags!=b.flags||
       !read(ctx,&y)||x!=y||!snapshot(ctx,&c)||a.chip!=c.chip||a.flags!=c.flags)return 0;
    *out=(struct ub_clock_evidence){a,x};return 1;
}
/* Gate bit alone does not prove parent clock, frequency or clock delivery. */
static inline int ub_clock_gate_enabled(uint32_t raw)
{return raw!=UINT32_MAX&&!!(raw&UB_MGMT_GATE);}
#endif
