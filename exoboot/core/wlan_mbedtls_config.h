/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_WLAN_MBEDTLS_CONFIG_H
#define EXO_WLAN_MBEDTLS_CONFIG_H
/* Separate reference build; not the IPMI PBKDF2 or future TLS config. */
#define MBEDTLS_AES_C
#define MBEDTLS_GCM_C
#define MBEDTLS_AES_ROM_TABLES
#define MBEDTLS_AES_FEWER_TABLES
#define MBEDTLS_BLOCK_CIPHER_NO_DECRYPT
#endif
