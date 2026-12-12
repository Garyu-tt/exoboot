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
/* Offline ESCAN accumulator. Partial payload uses a normalized LE
 * buflen/version/sync_id/bss_count header followed by a bounded BSS vector.
 * Version is supplied by the capture adapter, not auto-detected.
 * Terminal events are already normalized by that adapter. No scan commands. */
#define FM_ESCAN_HEADER 12u
#define FM_ESCAN_TIMEOUT_MS 30000u
enum fm_escan_event { FM_ESCAN_PARTIAL, FM_ESCAN_SUCCESS, FM_ESCAN_ABORT };
enum fm_escan_result { FM_ESCAN_IGNORED, FM_ESCAN_PENDING, FM_ESCAN_PUBLISHED, FM_ESCAN_FAILED };
struct fm_escan {
    uint32_t epoch,sequence,started,version;
    uint16_t sync_id;
    unsigned active,count;
    struct nw_ap ap[NW_MAX_AP];
};
/* Zero initialize session. Caller serializes input, cache and session;
 * supplies unique event identity and monotonic wrapping millisecond time. */
int fm_escan_begin(struct fm_escan *s,const struct nw_cache *cache,
    uint32_t epoch,uint32_t sequence,uint16_t sync_id,uint32_t version,uint32_t now);
enum fm_escan_result fm_escan_accept(struct fm_escan *s,struct nw_cache *cache,
    uint32_t epoch,uint32_t sequence,uint16_t sync_id,enum fm_escan_event event,
    const uint8_t *data,size_t size,uint32_t now);
#endif
