/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_REMOTE_LINUX_DIRECT16_WIRE_H
#define EXOBOOT_REMOTE_LINUX_DIRECT16_WIRE_H

#include "linux_direct14.h"
#include "usb_command.h"

/* Unaligned ABI2 fields, serial ring and native storage sectors. */
static inline uint32_t exo_ld16_crc_bytes(const uint8_t *bytes, size_t count)
{
    uint32_t crc = UINT32_MAX;
    for (size_t i = 0; i < count; ++i)
        crc = linux_direct14_crc32c_octet(crc, bytes[i]);
    return ~crc;
}

#endif
