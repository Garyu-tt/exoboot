/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_WLAN_SUPPLICANT_MEMORY_H
#define EXO_WLAN_SUPPLICANT_MEMORY_H
#include <stddef.h>
int wsm_begin(void *base,size_t n);
int wsm_end(int retired);
size_t wsm_peak(void);
int wsm_faulted(void);
void *wsm_malloc(size_t n);
void *wsm_realloc(void *p,size_t n);
void wsm_free(void *p);
char *wsm_strdup(const char *s);
#endif
