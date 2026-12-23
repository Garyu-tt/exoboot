#include <assert.h>
#include <stdio.h>
#include "wind_alpha4.h"
int main(void) {
    _Static_assert(sizeof(zephyr_wind_alpha4)==512,"asset size");
    unsigned nonzero=0,full=0;
    for (unsigned i=0;i<sizeof zephyr_wind_alpha4;i++) {
        for(unsigned shift=0;shift<=4;shift+=4) {
            unsigned a=(zephyr_wind_alpha4[i]>>shift)&15u;
            nonzero+=a>0; full+=a==15;
        }
    }
    assert(nonzero>0 && full>0 && nonzero<1024);
    for(unsigned i=0;i<16;i++) assert(!zephyr_wind_alpha4[i] && !zephyr_wind_alpha4[496+i]);
    printf("asset: %zu bytes, %u visible, %u opaque pixels PASS\n",sizeof zephyr_wind_alpha4,nonzero,full);
}
