/* SPDX-License-Identifier: GPL-2.0-only */
/* Force-included only for the upstream ARMv4T compile audit.
 * Substitute upstream includes.h's POSIX socket headers, not the OS APIs.
 * No fake entropy, clock, allocator, radio or cryptographic implementation. */
#ifndef INCLUDES_H
#define INCLUDES_H
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include <ctype.h>
#include <errno.h>
#if !defined(__arm__) || __BYTE_ORDER__ != __ORDER_LITTLE_ENDIAN__
#error Expected little-endian ARM target
#endif
#define __BYTE_ORDER 1234
#define __LITTLE_ENDIAN 1234
#define __BIG_ENDIAN 4321
#define bswap_16 __builtin_bswap16
#define bswap_32 __builtin_bswap32
#define bswap_64 __builtin_bswap64
#ifdef EXO_WPA_ARENA
#include "wlan_supplicant_memory.h"
#include "wlan_diag_format.h"
#define os_snprintf wdf_snprintf
#define os_malloc wsm_malloc
#define os_realloc wsm_realloc
#define os_free wsm_free
#define os_strdup wsm_strdup
#endif
#ifdef EXO_ARM_LAB
struct in_addr { uint32_t s_addr; };
typedef unsigned gid_t;
#define htonl __builtin_bswap32
#define ntohl __builtin_bswap32
#endif
#endif
