/* SPDX-License-Identifier: GPL-2.0-only */
#include <stdio.h>
#include "../exoboot/core/p0_ccplex_power.h"
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"line %d\n",__LINE__); return 1; } } while (0)
int main(void)
{
    const struct exo_p0_power_check need = {UINT32_C(0x21), UINT32_C(6)};
    CHECK(exo_p0_power_sample(need,0,0x21,6)==EXO_P0_SAMPLE_READY);
    CHECK(exo_p0_power_sample(need,1,0x21,6)==EXO_P0_SAMPLE_UNREADABLE);
    CHECK(exo_p0_power_sample(need,0,0x20,6)==EXO_P0_SAMPLE_BUSY);
    CHECK(exo_p0_power_sample(need,0,0x21,2)==EXO_P0_SAMPLE_BUSY);
    CHECK(exo_p0_power_sample(need,0,0x21,4)==EXO_P0_SAMPLE_BUSY);
    CHECK(exo_p0_power_sample(need,0,UINT32_MAX,6)==EXO_P0_SAMPLE_UNREADABLE);
    CHECK(exo_p0_power_sample(need,0,0x21,UINT32_MAX)==EXO_P0_SAMPLE_UNREADABLE);
    CHECK(exo_p0_power_sample((struct exo_p0_power_check){0,6},0,0x21,6)==EXO_P0_SAMPLE_UNREADABLE);
    CHECK(exo_p0_power_sample((struct exo_p0_power_check){0x21,0},0,0x21,6)==EXO_P0_SAMPLE_UNREADABLE);
    unsigned samples = 0;
    for(unsigned rails=0;rails<64;++rails)
        for(unsigned clk=0;clk<8;++clk)
            for(int err=0;err<=1;++err) {
                enum exo_p0_sample expected=err?EXO_P0_SAMPLE_UNREADABLE:
                    (rails%2 && rails>=32 && clk>=6?EXO_P0_SAMPLE_READY:EXO_P0_SAMPLE_BUSY);
                CHECK(exo_p0_power_sample(need,err,rails,clk)==expected);
                ++samples;
            }
    printf("P0 power/readback precheck PASSED: %u model samples\n",samples);
    return 0;
}
