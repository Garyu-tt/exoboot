/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef TEST_GFX_UTILS_H
#define TEST_GFX_UTILS_H
#include <utils/types.h>
struct mock_console { bool mute; };
extern struct mock_console gfx_con;
#define EPRINTF(...) ((void)0)
#define EPRINTFARGS(...) ((void)0)
void gfx_printf(const char *, ...);
#endif
