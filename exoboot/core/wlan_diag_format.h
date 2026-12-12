/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_WLAN_DIAG_FORMAT_H
#define EXO_WLAN_DIAG_FORMAT_H
#include <stddef.h>
/* Restricted diagnostic formatting used by the pinned station core.
 * Only literals, %u, %s and %% are supported, not general printf. */
int wdf_snprintf(char *out,size_t size,const char *fmt,...);
#endif
