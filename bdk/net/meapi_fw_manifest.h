/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_MEAPI_FW_MANIFEST_H
#define EXO_MEAPI_FW_MANIFEST_H
#include "meapi_fw_bundle.h"
#define FB_MANIFEST_SIZE 152u
/* FWM1 fixed LE format, pin supplied via independent trusted provisioning.
 * No signature trust root or real provisioning implemented here. */
int fb_manifest_decode(const uint8_t *data,size_t size,const uint8_t pin[32],
                       fb_hash_fn sha256,struct fb_manifest *out);
#endif
