/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_STORAGE_GFX_STUB_H
#define EXOBOOT_STORAGE_GFX_STUB_H

#include <utils/types.h>

typedef struct _exoboot_storage_gfx_con_t
{
	bool mute;
} exoboot_storage_gfx_con_t;

extern exoboot_storage_gfx_con_t gfx_con;

void gfx_eputs(const char *text);
void gfx_printf(const char *format, ...);

#define EPRINTF(text) gfx_eputs(text)
#define EPRINTFARGS(...) gfx_printf(__VA_ARGS__)

#endif
