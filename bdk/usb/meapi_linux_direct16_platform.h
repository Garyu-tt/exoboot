/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_MEAPI_LD16_PLATFORM_H
#define EXO_MEAPI_LD16_PLATFORM_H
#include <stdint.h>

/* Diagnostics only. A missing observation never contributes a zero sample.
 * "all" is the intersection over readable pairs, not all eight attempts. */
struct ld16_observations {
    uint32_t readable, any, all;
};

static inline void ld16_record_pair(struct ld16_observations *log, unsigned sample,
    uint32_t mask, uint32_t first, uint32_t second)
{
    if (sample>=8 || first!=second || (first & ~mask)) return;
    log->all=log->readable ? log->all & first : first;
    log->any|=first;
    log->readable|=1u<<sample;
}

/* Keep the bit order independent of the physical register layout. */
static inline uint32_t ld16_cpu_fields(uint32_t reset,uint32_t stop,uint32_t enabled)
{
    if (reset==UINT32_MAX || stop==UINT32_MAX || enabled==UINT32_MAX) return UINT32_MAX;
    return (reset&1u) | ((reset>>15)&2u) | ((reset>>22)&4u) |
        ((reset>>27)&8u) | ((reset>>25)&16u) | ((stop>>3)&32u) |
        (((enabled>>CLK_V_CPUG)&1u)<<6);
}

static inline uint32_t ld16_cpu_read(void)
{
    const uint32_t reset=CLOCK(CLK_RST_CONTROLLER_RST_CPU_CMPLX_SET);
    const uint32_t stop=CLOCK(CLK_RST_CONTROLLER_CLK_CPUG_CMPLX);
    const uint32_t enabled=CLOCK(CLK_RST_CONTROLLER_CLK_OUT_ENB_V);
    return ld16_cpu_fields(reset,stop,enabled);
}

/* A running display can fetch pixels while VIC is idle. Never switch the
 * window selector, latch updates, or change the assembly/active read mux.
 * These are just the visible settings, not evidence of DMA destinations. */
static inline int ld16_dc_clocked(void)
{
    const uint32_t clocks=CLOCK(CLK_RST_CONTROLLER_CLK_OUT_ENB_L);
    const uint32_t resets=CLOCK(CLK_RST_CONTROLLER_RST_DEVICES_L);
    const uint32_t need=(1u<<CLK_L_DISP1)|(1u<<CLK_L_HOST1X);
    return clocks!=UINT32_MAX && resets!=UINT32_MAX &&
        (clocks&need)==need && !(resets&need);
}

static inline uint32_t ld16_dc_read(void)
{
    if (!ld16_dc_clocked()) return UINT32_MAX;
    const uint32_t access=DISPLAY_A(DC_CMD_STATE_ACCESS);
    const uint32_t header=DISPLAY_A(DC_CMD_DISPLAY_WINDOW_HEADER);
    const uint32_t pending=DISPLAY_A(DC_CMD_STATE_CONTROL);
    const uint32_t command=DISPLAY_A(DC_CMD_DISPLAY_COMMAND);
    const uint32_t options=DISPLAY_A(DC_DISP_DISP_WIN_OPTIONS);
    const uint32_t a=DISPLAY_A(DC_WIN_AD_WIN_OPTIONS);
    const uint32_t b=DISPLAY_A(DC_WIN_BD_WIN_OPTIONS);
    const uint32_t c=DISPLAY_A(DC_WIN_CD_WIN_OPTIONS);
    const uint32_t d=DISPLAY_A(DC_D_WIN_DD_WIN_OPTIONS);
    if (access==UINT32_MAX || header==UINT32_MAX || pending==UINT32_MAX ||
        command==UINT32_MAX || options==UINT32_MAX || a==UINT32_MAX ||
        b==UINT32_MAX || c==UINT32_MAX || d==UINT32_MAX ||
        access!=DISPLAY_A(DC_CMD_STATE_ACCESS) ||
        header!=DISPLAY_A(DC_CMD_DISPLAY_WINDOW_HEADER) ||
        pending!=DISPLAY_A(DC_CMD_STATE_CONTROL) || !ld16_dc_clocked()) return UINT32_MAX;
    const uint32_t requests=GENERAL_ACT_REQ|WIN_A_ACT_REQ|WIN_B_ACT_REQ|
        WIN_C_ACT_REQ|WIN_D_ACT_REQ|CURSOR_ACT_REQ;
    return ((a&WIN_ENABLE)?1u:0u) | ((b&WIN_ENABLE)?2u:0u) |
        ((c&WIN_ENABLE)?4u:0u) | ((d&WIN_ENABLE)?8u:0u) |
        ((options&CURSOR_ENABLE)?16u:0u) | (command&DISP_CTRL_MODE_MASK) |
        ((access&READ_MUX_ACTIVE)?128u:0u) | ((pending&requests)?256u:0u) |
        (((header>>WINDOW_SELECT)&15u)<<9);
}

static inline void ld16_sample_platform(unsigned i,struct ld16_observations *cpu,
    struct ld16_observations *dc)
{
    const uint32_t reset=ld16_cpu_read();
    ld16_record_pair(cpu,i,127,reset,ld16_cpu_read());
    const uint32_t display=ld16_dc_read();
    ld16_record_pair(dc,i,8191,display,ld16_dc_read());
}
#endif
