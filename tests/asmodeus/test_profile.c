/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "profile.h"

int main(void)
{
    struct as_profile a = {0}, g = {0};
    uint32_t t[AS_DOMAIN_COUNT] = {0};
    unsigned cases = 0;
    for (unsigned d = 0; d < AS_DOMAIN_COUNT; ++d) {
        for (unsigned dock = 0; dock <= 1; ++dock) {
            for (unsigned ch = 0; ch <= AS_OFFICIAL_CHARGER; ++ch) {
                struct as_context c = {dock, (enum as_charger)ch};
                enum as_mode expected = dock ? AS_DOCKED : ch == AS_USB_CHARGER ? AS_USB :
                    ch == AS_OFFICIAL_CHARGER ? AS_OFFICIAL : ch ? AS_CHARGING : AS_HANDHELD;
                struct as_choice r = as_resolve(t, &a, &g, c, d);
                assert(r.source == AS_STOCK && !r.requested); ++cases;
                g.target[AS_HANDHELD][d] = 1;
                r = as_resolve(t, &a, &g, c, d);
                assert(r.source == AS_GLOBAL && r.requested == 1); ++cases;
                a.target[AS_HANDHELD][d] = 2;
                g.target[expected][d] = 3;
                r = as_resolve(t, &a, &g, c, d);
                assert(r.source == AS_APP && r.requested == 2); ++cases;
                a.target[expected][d] = 4;
                r = as_resolve(t, &a, &g, c, d);
                assert(r.source == AS_APP && r.requested == 4 && r.mode == expected); ++cases;
                t[d] = 5;
                r = as_resolve(t, &a, &g, c, d);
                assert(r.source == AS_TEMP && r.requested == 5); ++cases;
                t[d] = 0; a = (struct as_profile){0}; g = (struct as_profile){0};
            }
        }
    }
    g.target[AS_OFFICIAL][AS_CPU] = 9;
    assert(as_resolve(t, &a, &g, (struct as_context){0, AS_USB_CHARGER}, AS_CPU).source == AS_STOCK); ++cases;
    assert(as_resolve(t, &a, &g, (struct as_context){2, AS_USB_CHARGER}, AS_CPU).source == AS_STOCK); ++cases;
    assert(as_resolve(t, &a, &g, (struct as_context){0, (enum as_charger)99}, AS_CPU).source == AS_STOCK); ++cases;
    assert(as_resolve(t, &a, &g, (struct as_context){0, AS_NO_CHARGER}, AS_DOMAIN_COUNT).source == AS_STOCK); ++cases;
    assert(as_resolve(NULL, NULL, NULL, (struct as_context){0, AS_NO_CHARGER}, AS_CPU).source == AS_STOCK); ++cases;
    printf("ASMODEUS profile checks: %u PASS\n", cases);
    return 0;
}
