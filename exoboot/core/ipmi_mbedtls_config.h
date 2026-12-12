/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_IPMI_MBEDTLS_CONFIG_H
#define EXO_IPMI_MBEDTLS_CONFIG_H
/* Minimal reference build, not a Nyx firmware configuration. */
#define MBEDTLS_MD_C
#define MBEDTLS_SHA256_C
#define MBEDTLS_PKCS5_C
#define MBEDTLS_DEPRECATED_REMOVED
#define MBEDTLS_PLATFORM_C
#define MBEDTLS_PLATFORM_MEMORY
#define MBEDTLS_PLATFORM_CALLOC_MACRO exo_iv_calloc
#define MBEDTLS_PLATFORM_FREE_MACRO exo_iv_free
#include <stddef.h>
void *exo_iv_calloc(size_t n,size_t size);
void exo_iv_free(void *ptr);
#endif
