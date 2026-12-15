/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "chord.h"
int main(void)
{
    unsigned checks = 0;
#define CHECK(x) do { assert(x); ++checks; } while (0)
    for (unsigned d = 0; d <= 300; ++d) {
        struct z_chord s = {0};
        CHECK(z_step(&s,1,0,0,0)==Z_NONE);
        CHECK(z_step(&s,1,1,0,100)==Z_NONE);
        CHECK(z_step(&s,1,1,1,100+d)==(d<=150?Z_TOGGLE:Z_CAPTURE));
        CHECK(z_step(&s,1,1,1,500)==Z_NONE);
        CHECK(z_step(&s,1,0,1,501)==Z_NONE);
        CHECK(z_step(&s,1,1,1,502)==Z_NONE);
        CHECK(z_step(&s,1,0,0,503)==Z_NONE);
        CHECK(z_step(&s,1,1,1,504)==Z_TOGGLE);
    }
    struct z_chord s = {0};
    CHECK(z_step(&s,1,1,1,0)==Z_NONE);
    CHECK(z_step(&s,1,0,0,1)==Z_NONE);
    CHECK(z_step(&s,1,0,1,2)==Z_NONE);
    CHECK(z_step(&s,1,1,1,3)==Z_TOGGLE);
    CHECK(z_step(&s,0,0,0,4)==Z_NONE);
    CHECK(z_step(&s,1,1,1,5)==Z_NONE);
    CHECK(z_step(&s,1,0,0,6)==Z_NONE);
    CHECK(z_step(&s,1,1,0,7)==Z_NONE);
    CHECK(z_step(&s,1,0,0,8)==Z_CAPTURE);
    CHECK(z_step(&s,1,0,0,9)==Z_NONE);
    CHECK(z_step(&s,1,1,0,UINT32_MAX-10)==Z_NONE);
    CHECK(z_step(&s,1,1,1,5)==Z_TOGGLE);
    CHECK(z_step(&s,0,0,0,6)==Z_NONE);
    CHECK(z_step(&s,1,0,0,7)==Z_NONE);
    CHECK(z_step(&s,1,1,0,8)==Z_NONE);
    CHECK(z_step(&s,0,0,0,9)==Z_NONE);
    CHECK(z_step(&s,1,0,0,10)==Z_NONE);
    printf("ZEPHYR chord: %u checks PASS\n", checks);
    return 0;
}
