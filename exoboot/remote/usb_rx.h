/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_USB_RX_H
#define EXO_USB_RX_H
#include <stdint.h>
/* Bounded one-transaction receive state. Only the USB owner may submit.
 * Timeout preserves the outstanding DMA request; errors require teardown
 * before buffer reuse. No scheduler, GUI, or guest dependencies. */
enum exo_rx_phase { EXO_RX_IDLE, EXO_RX_PENDING, EXO_RX_COMPLETE, EXO_RX_FAILED };
struct exo_rx { enum exo_rx_phase phase; uint32_t expected; };
static inline int exo_rx_begin(struct exo_rx *s,uint32_t len){
    if(!s || s->phase!=EXO_RX_IDLE || !len)return 0;
    s->expected=len;s->phase=EXO_RX_PENDING;return 1;
}
static inline enum exo_rx_phase exo_rx_poll(struct exo_rx *s,int timeout,int error,uint32_t got){
    if(s->phase!=EXO_RX_PENDING)return s->phase;
    if(timeout&&!error)return s->phase;
    s->phase=error||got!=s->expected?EXO_RX_FAILED:EXO_RX_COMPLETE;
    return s->phase;
}
#endif
