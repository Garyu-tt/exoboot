/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_MEAPI_FULLMAC_H
#define EXO_MEAPI_FULLMAC_H
#include "meapi_wlan.h"
#define FM_BSS_VERSION 109u
#define FM_BSS_FIXED 128u
#define FM_BSS_MAX 4096u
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
#endif
