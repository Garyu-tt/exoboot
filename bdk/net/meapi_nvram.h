/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_MEAPI_NVRAM_H
#define EXO_MEAPI_NVRAM_H
#include <stdint.h>
#include <stddef.h>

/* Offline structural validator for a normalized single-device Broadcom
 * NVRAM blob. No calibration defaults, MAC substitution, or firmware I/O.
 * Limits are Exoboot lab policy, not a universal firmware specification. */
#define FN_MAX_BYTES 65536u
#define FN_MAX_KEYS 512u
#define FN_MAX_KEY 64u
#define FN_MAX_VALUE 1024u
struct fn_info {
    uint32_t bytes,entries;
};
int fn_inspect(const uint8_t *data,size_t size,struct fn_info *out);
#endif
