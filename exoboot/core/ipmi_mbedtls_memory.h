/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_IPMI_MBEDTLS_MEMORY_H
#define EXO_IPMI_MBEDTLS_MEMORY_H
#include <stddef.h>
/* Exclusive synchronous scope for the pinned SHA256/MD/PKCS5 subset.
 * Not a general allocator, not thread-safe, no other Mbed TLS users. */
int exo_iv_memory_begin(void);
int exo_iv_memory_end(void);
void *exo_iv_calloc(size_t n,size_t size);
void exo_iv_free(void *ptr);
#endif
