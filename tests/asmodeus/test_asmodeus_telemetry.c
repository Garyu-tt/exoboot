/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "asmodeus_telemetry.h"
int main(void)
{
    unsigned checks = 0;
#define CHECK(x) do { assert(x); ++checks; } while (0)
    static struct exo_tm_registry registry, before;
    struct as_tel_view v = as_tel_read(NULL, 0);
    for (unsigned i=0; i<AS_TEL_COUNT; ++i) {
        CHECK(v.metric[i].state == EXO_TM_UNOBSERVED);
        CHECK(v.metric[i].value == EXO_TM_NA);
    }
    static const unsigned ids[] = {EXO_TM_SOC_CENTIC, EXO_TM_PCB_C,
        EXO_TM_CPU_KHZ, EXO_TM_SCLK_KHZ, EXO_TM_EMC_KHZ, EXO_TM_FAN_PERCENT,
        EXO_TM_FAN_RPM, EXO_TM_BAT_MV, EXO_TM_BAT_UA, EXO_TM_BAT_MW};
    _Static_assert(sizeof ids / sizeof ids[0] == AS_TEL_COUNT-1, "mapping");
    for (unsigned i=0; i<sizeof ids / sizeof ids[0]; ++i) {
        memset(&registry, 0, sizeof registry);
        uint32_t start = UINT32_MAX-10u;
        exo_tm_publish(&registry, ids[i], start, i==8 ? -120000 : (int32_t)i);
        before = registry;
        v = as_tel_read(&registry, 2);
        CHECK(v.generation == 1 && v.observed_at_ms == 2);
        for (unsigned j=0; j<AS_TEL_COUNT; ++j) {
            CHECK(v.metric[j].state == (i==j ? EXO_TM_VALID : EXO_TM_UNOBSERVED));
            CHECK(v.metric[j].value == (i==j ? (i==8 ? -120000 : (int32_t)i) : EXO_TM_NA));
        }
        CHECK(v.metric[i].at_ms == start);
        CHECK(memcmp(&registry, &before, sizeof registry) == 0);
        v = as_tel_read(&registry, start + 3u*exo_tm_interval(ids[i])-1u);
        CHECK(v.metric[i].state == EXO_TM_VALID);
        v = as_tel_read(&registry, start + 3u*exo_tm_interval(ids[i]));
        CHECK(v.metric[i].state == EXO_TM_STALE && v.metric[i].value == EXO_TM_NA);
        exo_tm_publish(&registry, ids[i], 20, EXO_TM_NA);
        v = as_tel_read(&registry, 20);
        CHECK(v.metric[i].state == EXO_TM_FAILED && v.metric[i].value == EXO_TM_NA);
    }
    printf("R09 telemetry projection: %u checks PASS\n", checks);
    return 0;
}
