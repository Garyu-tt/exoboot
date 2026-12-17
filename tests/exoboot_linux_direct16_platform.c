/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <soc/clock.h>
#include <display/di.h>

/* Function-valued imports: any attempt to write MMIO fails compilation. */
static uint32_t car[0x500], dc[0x1000];
static unsigned dc_reads, unstable;
static uint32_t mock_dc(unsigned reg)
{
    ++dc_reads;
    assert(reg<0x1000);
    return dc[reg] ^ ((unstable && dc_reads==10)?READ_MUX_ACTIVE:0);
}
#define CLOCK(r) ((uint32_t)car[(r)])
#define DISPLAY_A(r) mock_dc(r)
#include "../bdk/usb/meapi_linux_direct16_platform.h"

int main(void)
{
    const unsigned reset_bits[]={0,16,24,30,29};
    for (unsigned i=0;i<128;++i) {
        uint32_t reset=0;
        for (unsigned n=0;n<5;++n)
            if (i & (1u<<n)) reset|=1u<<reset_bits[n];
        assert(ld16_cpu_fields(reset,(i&32u)?256:0,(i&64u)?1u<<CLK_V_CPUG:0)==i);
    }
    assert(ld16_cpu_fields(0x61010001u,256,0)==63);
    assert(ld16_cpu_fields(UINT32_MAX,0,0)==UINT32_MAX);
    assert(ld16_cpu_fields(0,UINT32_MAX,0)==UINT32_MAX);
    assert(ld16_cpu_fields(0,0,UINT32_MAX)==UINT32_MAX);
    struct ld16_observations cpu={0}, display={0};
    assert(ld16_dc_read()==UINT32_MAX && !dc_reads);
    car[CLK_RST_CONTROLLER_CLK_OUT_ENB_L]=1u<<CLK_L_DISP1;
    assert(ld16_dc_read()==UINT32_MAX && !dc_reads);
    car[CLK_RST_CONTROLLER_CLK_OUT_ENB_L]|=1u<<CLK_L_HOST1X;
    car[CLK_RST_CONTROLLER_RST_DEVICES_L]=1u<<CLK_L_DISP1;
    assert(ld16_dc_read()==UINT32_MAX && !dc_reads);
    car[CLK_RST_CONTROLLER_RST_DEVICES_L]=0;
    dc[DC_CMD_DISPLAY_WINDOW_HEADER]=WINDOW_D_SELECT;
    dc[DC_CMD_DISPLAY_COMMAND]=DISP_CTRL_MODE_C_DISPLAY;
    dc[DC_WIN_AD_WIN_OPTIONS]=WIN_ENABLE;
    assert(ld16_dc_read()==(4096|32|1));
    dc_reads=0;
    unstable=1;
    assert(ld16_dc_read()==UINT32_MAX);
    unstable=0;
    dc[DC_CMD_STATE_ACCESS]=READ_MUX_ACTIVE;
    dc[DC_CMD_STATE_CONTROL]=WIN_B_ACT_REQ;
    dc[DC_DISP_DISP_WIN_OPTIONS]=CURSOR_ENABLE;
    dc[DC_WIN_BD_WIN_OPTIONS]=dc[DC_WIN_CD_WIN_OPTIONS]=dc[DC_D_WIN_DD_WIN_OPTIONS]=WIN_ENABLE;
    assert(ld16_dc_read()==(4096|256|128|32|31));
    dc[DC_WIN_CD_WIN_OPTIONS]=UINT32_MAX;
    ld16_sample_platform(0,&cpu,&display);
    assert(!display.readable && cpu.readable==1 && !cpu.any);
    dc[DC_WIN_CD_WIN_OPTIONS]=0;
    car[CLK_RST_CONTROLLER_RST_CPU_CMPLX_SET]=0x61010001;
    ld16_sample_platform(1,&cpu,&display);
    assert(cpu.readable==3 && !cpu.all && cpu.any==31);
    assert(display.readable==2 && display.any==display.all && display.any==ld16_dc_read());
    ld16_record_pair(&cpu,2,127,32,31);
    ld16_record_pair(&cpu,3,127,UINT32_MAX,UINT32_MAX);
    ld16_record_pair(&cpu,8,127,63,63);
    assert(cpu.readable==3 && cpu.any==31);
    puts("PASS 128 CPU combinations, missing/torn reads, clocks, reset, window and active/assembly distinction");
}
