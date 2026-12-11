/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_NATIVE_WLAN_H
#define EXO_NATIVE_WLAN_H
#include <stdint.h>
#include <stddef.h>

/* WLS1, little-endian fields. Trusted local driver snapshot, not an
 * authenticated wire protocol. No DMA buffers or hardware pointers. */
#define NW_MAX_AP 32u
#define NW_HEADER 16u
#define NW_RECORD 44u
#define NW_TTL_MS 30000u
/* Advertised classification only; not negotiated or authenticated state. */
enum nw_security { NW_OPEN, NW_WPA2, NW_WPA3, NW_ENTERPRISE, NW_UNKNOWN };
struct nw_ap {
    uint8_t bssid[6],ssid_len,security;
    uint16_t mhz;
    uint8_t signal,active,ssid[32];
};
struct nw_cache {
    uint32_t epoch,sequence,observed_at;
    unsigned count;
    struct nw_ap ap[NW_MAX_AP];
};
void nw_reset(struct nw_cache *c,uint32_t epoch);
int nw_publish(struct nw_cache *c,const uint8_t *data,size_t size,uint32_t now);
unsigned nw_count(const struct nw_cache *c,uint32_t now);
/* Production BDK has no qualified physical driver yet. */
const char *nw_platform_status(void);
#endif
