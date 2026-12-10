/* SPDX-License-Identifier: GPL-2.0-only */
#include "../exoboot/remote/usb_rx.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    struct exo_rx s={0};
    assert(!exo_rx_begin(&s,0));
    assert(exo_rx_begin(&s,32));assert(!exo_rx_begin(&s,32));
    for(unsigned i=0;i<1000;i++){
        assert(exo_rx_poll(&s,1,0,0)==EXO_RX_PENDING);
        assert(!exo_rx_begin(&s,32));
    }
    assert(exo_rx_poll(&s,0,0,32)==EXO_RX_COMPLETE);
    assert(!exo_rx_begin(&s,32));
    s=(struct exo_rx){0};
    assert(exo_rx_begin(&s,4096));
    assert(exo_rx_poll(&s,0,0,4095)==EXO_RX_FAILED);
    assert(!exo_rx_begin(&s,4096));
    s=(struct exo_rx){0};
    assert(exo_rx_begin(&s,32));
    assert(exo_rx_poll(&s,0,1,32)==EXO_RX_FAILED);
    assert(exo_rx_poll(&s,1,0,0)==EXO_RX_FAILED);
    puts("EXR bounded RX lifecycle PASS");
}
