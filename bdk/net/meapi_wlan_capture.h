/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_WLAN_CAPTURE_H
#define EXO_WLAN_CAPTURE_H
#include "meapi_fw_manifest.h"
#include "meapi_fullmac.h"
#include "meapi_wlan_platform.h"

enum wc_result { WC_OK, WC_INPUT, WC_PLATFORM, WC_PCI, WC_MANIFEST, WC_BUNDLE, WC_SCAN };
/* Offline integration of immutable local capture fixtures. The supplied
 * board/chip observations and manifest pin need independent provenance.
 * PCI identity is decoded from the captured configuration, not the caller's
 * identity struct. No hardware operations or transport authorization. */
struct wc_capture {
    const struct wp_state *platform;
    uint32_t epoch,sequence,now;
    struct fb_identity observed;
    struct fb_blob pci,manifest;
    uint8_t manifest_pin[32];
    struct fb_blob blobs[FB_COUNT];
    const struct fm_record *records;
    unsigned count;
};
enum wc_result wc_import(struct nw_cache *cache,const struct wc_capture *capture,fb_hash_fn sha256);
/* Explicit D11AC mode; requires independently established firmware ABI. */
enum wc_result wc_import_d11ac(struct nw_cache *cache,const struct wc_capture *capture,fb_hash_fn sha256);
#endif
