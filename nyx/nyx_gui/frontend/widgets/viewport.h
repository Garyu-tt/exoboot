/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_VIEWPORT_H
#define EXO_VIEWPORT_H
/* Only the persistent shell and migrated detail windows use this viewport.
 * Legacy fullscreen windows remain unchanged. */
#define EXO_SCREEN_W 1280
#define EXO_SCREEN_H 720
#define EXO_HEADER_H 32
#define EXO_RAIL_W 240
#define EXO_VIEW_W (EXO_SCREEN_W - EXO_RAIL_W)
#define EXO_VIEW_H (EXO_SCREEN_H - EXO_HEADER_H)
#define EXO_SCROLL_WIDTH 6
#define EXO_SCROLL_INSET 4
#endif
