/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_MEAPI_FW_BUNDLE_H
#define EXO_MEAPI_FW_BUNDLE_H
#include "meapi_pcie.h"
#include "meapi_nvram.h"
#define FB_DIGEST 32u
#define FB_BOARD 16u
#define FB_FW_MAX (4u*1024u*1024u)
#define FB_REG_MAX (256u*1024u)
enum fb_kind { FB_FIRMWARE, FB_NVRAM, FB_REGULATORY, FB_COUNT };
struct fb_identity {
    uint8_t board[FB_BOARD];
    uint32_t chip;
    uint16_t chip_rev;
    struct mp_endpoint pci;
};
struct fb_pin {
    uint32_t size;
    uint8_t sha256[FB_DIGEST];
};
struct fb_manifest {
    struct fb_identity identity;
    struct fb_pin pins[FB_COUNT];
};
struct fb_blob { const uint8_t *data; size_t size; };
typedef int (*fb_hash_fn)(const uint8_t *,size_t,uint8_t [FB_DIGEST]);
/* Offline exact-match check. Manifest and identity are trusted inputs;
 * immutable blobs and a trusted SHA-256 implementation are required.
 * Never loads firmware or grants permission to activate hardware. */
int fb_check(const struct fb_manifest *manifest,const struct fb_identity *observed,
             const struct fb_blob blobs[FB_COUNT],fb_hash_fn sha256);
#endif
