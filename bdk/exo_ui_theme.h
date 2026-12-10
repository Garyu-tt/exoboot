/* SPDX-License-Identifier: GPL-2.0-only
 * Exoboot Obsidian design tokens. No LVGL or hardware dependencies.
 * RGB values are 24-bit; convert explicitly for native framebuffers.
 */
#ifndef EXO_UI_THEME_H
#define EXO_UI_THEME_H

#define EXO_BASE 0x0A0E15u
#define EXO_CHROME 0x131A24u
#define EXO_SURFACE 0x141D29u
#define EXO_BORDER 0x293749u
#define EXO_ACTIVE 0x153D50u
#define EXO_ACCENT 0x65CFFFu
#define EXO_TEXT 0xE4EAF2u
#define EXO_MUTED 0x9DAFC3u
#define EXO_DISABLED 0x30363Du
#define EXO_DISABLED_TEXT 0xA0A0A0u
#define EXO_DEEP 0x090C12u
#define EXO_RAISED 0x182330u
#define EXO_ACCENT_MID 0x49A9D5u
#define EXO_ACCENT_DARK 0x387A9Eu

#define EXO_ARGB(rgb) (0xFF000000u | (rgb))

/* Preserve the on-disk legacy factory pair; do not rewrite config files. */
#define EXO_THEME_LEGACY_BG 0x101E30u
#define EXO_UI_WIDTH 1280
#define EXO_UI_HEIGHT 720
#define EXO_UI_CONTENT_HEIGHT 656
#define EXO_UI_SIDEBAR_WIDTH 280
#define EXO_UI_NAV_Y 78
#define EXO_UI_NAV_HEIGHT 46
#define EXO_UI_NAV_STEP 50
#define EXO_UI_MARGIN 32
#define EXO_UI_COLUMN_STEP 598
#define EXO_UI_ROW_WIDTH 936
#define EXO_UI_ROW_HEIGHT 65
#define EXO_UI_ROW_Y 86
#define EXO_UI_ROW_STEP 74
#define EXO_UI_DETAIL_STEP 116
#define EXO_UI_ROW_INSET 20
#define EXO_UI_FOCUS_WIDTH 3
#define EXO_UI_RADIUS 0
#define EXO_UI_METRIC_WIDTH 278
#define EXO_UI_METRIC_HEIGHT 100
#define EXO_UI_METRIC_STEP 298
#define EXO_UI_MODAL_OPACITY 60
#define EXO_THEME_LEGACY_HUE 205

#define EXO_IS_DEFAULT_THEME(bg, hue) \
    ((bg) == EXO_THEME_LEGACY_BG && (hue) == EXO_THEME_LEGACY_HUE)

#endif
