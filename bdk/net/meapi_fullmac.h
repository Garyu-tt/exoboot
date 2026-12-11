/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_MEAPI_FULLMAC_H
#define EXO_MEAPI_FULLMAC_H
#include "meapi_wlan.h"
#define FM_BSS_VERSION 109u
#define FM_BSS_FIXED 128u
#define FM_BSS_MAX 4096u
#define FM_SCAN_HEADER 12u
#define FM_SCAN_MAX (FM_SCAN_HEADER+NW_MAX_AP*FM_BSS_MAX)
/* Offline v109 BSS result adapter, for the naturally aligned LE layout.
 * A qualified backend supplies decoded control-channel frequency.
 * No bus I/O, commands, firmware loading or association. */
struct fm_record {
    const uint8_t *data;
    size_t size;
    uint16_t mhz;
};
int fm_decode(const struct fm_record *record,struct nw_ap *out);
int fm_publish(struct nw_cache *cache,uint32_t epoch,uint32_t sequence,
    const struct fm_record *records,unsigned count,uint32_t now);
/* Explicit D11AC candidate ABI, not auto-detection or regulatory policy.
 * Only common 2.4/5 GHz 20/40/80 MHz channel plans are supported. */
int fm_d11ac_frequency(uint16_t chanspec,uint16_t *mhz);
int fm_publish_d11ac(struct nw_cache *cache,uint32_t epoch,uint32_t sequence,
    const struct fm_record *records,unsigned count,uint32_t now);
/* Completed normalized LE scan list, matching brcmf_scan_results fields.
 * Not an escan event, DMA buffer, or command response transport. The
 * caller supplies an immutable exact-length completed list and epoch. */
int fm_publish_scan_list(struct nw_cache *cache,uint32_t epoch,uint32_t sequence,
    const uint8_t *data,size_t size,uint32_t now);
#endif
