/* SPDX-License-Identifier: GPL-2.0-only
 *
 * Exoboot shared UI component library.
 *
 * Every screen resolves its rows, headers, list items, state marks and
 * dialogs through this header instead of building styles per menu. The rules
 * it encodes come from docs/DESIGN_SYSTEM.md and docs/UI_GUIDELINES.md:
 *
 *   - geometry comes from bdk/exo_ui_theme.h tokens, never literals;
 *   - a row is the only input owner; decoration never takes clicks;
 *   - focus/selection styling is derived, so "focused" looks identical
 *     everywhere;
 *   - nothing is invented: a state that has no data says so.
 *
 * The header is LVGL-only and allocation-free: styles live in static storage
 * and are built once, so a bootloader screen can call it without fragmenting
 * the heap.
 */
#ifndef EXO_COMPONENTS_H
#define EXO_COMPONENTS_H

#include <exo_ui_theme.h>
#include <libs/lvgl/lvgl.h>
#include <libs/lvgl/lv_themes/lv_theme_hekate.h>

/* ------------------------------------------------------------------ */
/* Metrics: one vocabulary for every screen.                           */
/* ------------------------------------------------------------------ */

/* Column 3 (content) geometry. Page inset, heading band and row box are
 * shared so a row is the same rectangle on every screen. */
#define EXO_C_PAGE_X          24
#define EXO_C_PAGE_Y          12
#define EXO_C_TITLE_H         34
#define EXO_C_SUBTITLE_Y      46
#define EXO_C_RULE_Y          80
#define EXO_C_BODY_Y          88
#define EXO_C_ROW_H           52
#define EXO_C_ROW_STEP        62
#define EXO_C_ROW_W           565
#define EXO_C_HELP_X          610
#define EXO_C_HELP_W          388

/* Column 2 (navigation) uses the router tokens so the sidebar and any
 * secondary list share one row rhythm. */
#define EXO_N_ROW_X           4
#define EXO_N_ROW_INSET       12

/* Detail/window chrome. */
#define EXO_W_INSET           24
#define EXO_W_ROW_STEP        76

/* Column 3 detail pane: the part of the screen that belongs to the selected
 * column-2 row. Its heading band matches the page heading band so a screen
 * that selects a row does not shift its own text. */
#define EXO_D_TITLE_Y         10
#define EXO_D_SUBTITLE_Y      44
#define EXO_D_RULE_Y          74
#define EXO_D_BODY_Y          84
#define EXO_D_ROW_H           52
#define EXO_D_ROW_STEP        62
#define EXO_D_ROW_W           520
#define EXO_D_HELP_W          520

/* ------------------------------------------------------------------ */
/* Row roles: what a row does, not what it looks like.                 */
/* ------------------------------------------------------------------ */
enum exo_row_role {
    EXO_ROW_ACTION,        /* opens something / performs a step        */
    EXO_ROW_CHOICE,        /* selects among values                     */
    EXO_ROW_TOGGLE,        /* boolean switch, indicator inside        */
    EXO_ROW_VALUE,         /* read-only reading                        */
    EXO_ROW_NAV,           /* moves within column 2                    */
    EXO_ROW_BACK,          /* return to the previous level             */
    EXO_ROW_ROLE_COUNT
};

/* ------------------------------------------------------------------ */
/* Styles. Built once; callers only read.                              */
/* ------------------------------------------------------------------ */
typedef struct {
    lv_style_t normal;      /* resting row surface                     */
    lv_style_t active;      /* focused / selected row                  */
    lv_style_t disabled;    /* cannot act: fill + text tokens          */
    lv_style_t title;       /* page heading                            */
    lv_style_t hint;        /* subtitle, help text, secondary labels   */
    lv_style_t body;        /* primary row text                        */
    lv_style_t nav;         /* column-2 row label                      */
    lv_style_t nav_active;  /* selected column-2 row label             */
    lv_style_t rule;        /* 1px separator                           */
    lv_style_t icon_stroke; /* vector glyph stroke (line.*)            */
    lv_style_t panel;       /* raised panel (modal / info block)       */
    bool ready;
} exo_style_set_t;

/* Honoured custom themes keep the user's palette; Obsidian applies otherwise. */
static inline bool exo_obsidian_active(unsigned bg, unsigned hue)
{
    return EXO_IS_DEFAULT_THEME(bg, hue) ? true : false;
}

static inline void exo_components_init(exo_style_set_t *s,
                                       unsigned theme_bg, unsigned theme_hue)
{
    if (s->ready) return;
    lv_theme_t *th = lv_theme_get_current();
    bool obsidian = exo_obsidian_active(theme_bg, theme_hue);

    /* Rows: identical on every screen, including Boot and Settings. */
    lv_style_copy(&s->normal, th->btn.rel);
    if (obsidian)
    {
        s->normal.body.main_color = LV_COLOR_HEX(EXO_SURFACE);
        s->normal.body.border.color = LV_COLOR_HEX(EXO_BORDER);
        s->normal.text.color = LV_COLOR_HEX(EXO_TEXT);
    }
    s->normal.body.grad_color = s->normal.body.main_color;
    s->normal.body.radius = EXO_UI_CORNER_ROW;
    s->normal.body.border.width = EXO_UI_BORDER_WIDTH;
    s->normal.body.border.part = LV_BORDER_FULL;
    s->normal.body.border.opa = LV_OPA_COVER;
    s->normal.body.empty = 0;
    s->normal.body.shadow.width = 0;
    s->normal.body.opa = LV_OPA_COVER;

    lv_style_copy(&s->active, &s->normal);
    if (obsidian)
    {
        s->active.body.main_color = LV_COLOR_HEX(EXO_ACTIVE);
        s->active.body.border.color = LV_COLOR_HEX(EXO_ACCENT);
    }
    else
    {
        s->active.body.main_color = th->btn.pr->body.main_color;
        s->active.body.border.color = COLOR_HOS_TURQUOISE_EX(theme_hue);
    }
    s->active.body.grad_color = s->active.body.main_color;
    s->active.body.border.width = EXO_UI_BORDER_FOCUS;

    lv_style_copy(&s->disabled, &s->normal);
    if (obsidian)
    {
        s->disabled.body.main_color = LV_COLOR_HEX(EXO_DISABLED);
        s->disabled.text.color = LV_COLOR_HEX(EXO_DISABLED_TEXT);
    }
    s->disabled.body.grad_color = s->disabled.body.main_color;

    /* Typography: two sizes only, exactly as the design system states. */
    lv_style_copy(&s->title, th->label.prim);
    s->title.text.font = &interui_30;
    s->title.text.letter_space = 1;
    s->title.text.color = obsidian ? LV_COLOR_HEX(EXO_ACCENT)
                                   : COLOR_HOS_TURQUOISE_EX(theme_hue);

    lv_style_copy(&s->hint, th->label.prim);
    s->hint.text.font = &interui_20;
    s->hint.text.letter_space = 1;
    if (obsidian) s->hint.text.color = LV_COLOR_HEX(EXO_MUTED);

    lv_style_copy(&s->body, &s->hint);
    s->body.text.letter_space = 0;
    if (obsidian) s->body.text.color = LV_COLOR_HEX(EXO_TEXT);

    lv_style_copy(&s->nav, &s->body);
    lv_style_copy(&s->nav_active, &s->nav);
    if (obsidian) s->nav_active.text.color = LV_COLOR_HEX(EXO_ACCENT);

    lv_style_copy(&s->rule, &lv_style_plain_color);
    s->rule.body.main_color = obsidian ? LV_COLOR_HEX(EXO_BORDER)
                                       : th->btn.rel->body.border.color;
    s->rule.body.grad_color = s->rule.body.main_color;
    s->rule.body.border.width = 0;
    s->rule.body.shadow.width = 0;
    s->rule.body.opa = LV_OPA_COVER;

    lv_style_copy(&s->icon_stroke, &lv_style_plain_color);
    s->icon_stroke.body.opa = LV_OPA_TRANSP;
    s->icon_stroke.body.border.width = 0;
    s->icon_stroke.line.width = 2;
    s->icon_stroke.line.rounded = 0;
    s->icon_stroke.line.opa = LV_OPA_COVER;
    s->icon_stroke.line.color = s->title.text.color;

    lv_style_copy(&s->panel, th->mbox.bg);
    if (obsidian)
    {
        s->panel.body.main_color = LV_COLOR_HEX(EXO_RAISED);
        s->panel.body.border.color = LV_COLOR_HEX(EXO_BORDER);
        s->panel.text.color = LV_COLOR_HEX(EXO_TEXT);
    }
    s->panel.body.grad_color = s->panel.body.main_color;
    s->panel.body.radius = EXO_UI_CORNER_PANEL;
    s->panel.body.border.width = EXO_UI_BORDER_WIDTH;
    s->panel.body.shadow.width = 0;
    s->panel.body.opa = LV_OPA_COVER;
    s->panel.text.font = &interui_20;

    s->ready = true;
}

/* ------------------------------------------------------------------ */
/* Primitives.                                                         */
/* ------------------------------------------------------------------ */

/* A row surface. `role` only affects the resting look and the clickability;
 * the caller always owns the action, so input dispatch is never hidden.
 *
 * The style set is taken non-const because LVGL 5.3 styles are mutable and
 * every lv_*_set_style() call takes a non-const pointer. Nothing here writes
 * through it. */
static inline lv_obj_t *exo_row_create(lv_obj_t *parent, exo_style_set_t *s,
                                       enum exo_row_role role,
                                       int x, int y, int w, int h)
{
    lv_obj_t *row = lv_btn_create(parent, NULL);
    lv_btn_set_fit(row, false, false);
    lv_btn_set_layout(row, LV_LAYOUT_OFF);
    lv_btn_set_style(row, LV_BTN_STYLE_REL, &s->normal);
    lv_btn_set_style(row, LV_BTN_STYLE_PR, &s->active);
    lv_btn_set_style(row, LV_BTN_STYLE_TGL_REL, &s->active);
    lv_btn_set_style(row, LV_BTN_STYLE_TGL_PR, &s->active);
    lv_btn_set_style(row, LV_BTN_STYLE_INA, &s->disabled);
    lv_obj_set_size(row, w, h);
    lv_obj_set_pos(row, x, y);
    /* No action is bound here: the caller binds it, which keeps every row's
     * dispatch explicit and inspectable. `role` is documentation plus the
     * resting look. */
    (void)role;
    return row;
}

/* The row's own label. Never clickable: the row owns input. */
static inline lv_obj_t *exo_row_label(lv_obj_t *row, exo_style_set_t *s,
                                      const char *text, int inset)
{
    lv_obj_t *label = lv_label_create(row, NULL);
    lv_obj_set_style(label, &s->body);
    lv_label_set_long_mode(label, LV_LABEL_LONG_DOT);
    lv_obj_set_width(label, lv_obj_get_width(row) - inset - 12);
    lv_label_set_text(label, text);
    lv_obj_align(label, NULL, LV_ALIGN_IN_LEFT_MID, inset, 0);
    lv_obj_set_click(label, false);
    return label;
}

/* A horizontal hairline, used under every page heading. */
static inline void exo_rule_create(lv_obj_t *parent, exo_style_set_t *s,
                                   int x, int y, int width)
{
    lv_obj_t *rule = lv_cont_create(parent, NULL);
    lv_cont_set_fit(rule, false, false);
    lv_cont_set_style(rule, &s->rule);
    lv_obj_set_size(rule, width, 1);
    lv_obj_set_pos(rule, x, y);
    lv_obj_set_click(rule, false);
}

/* Page heading block: title, subtitle, rule. Identical on every screen, so
 * moving between sections does not shift the eye line. */
static inline void exo_page_header(lv_obj_t *parent, const exo_style_set_t *s,
                                   const char *title, const char *subtitle,
                                   int width)
{
    lv_obj_t *heading = lv_label_create(parent, NULL);
    lv_obj_set_style(heading, &s->title);
    lv_label_set_text(heading, title);
    lv_obj_set_pos(heading, EXO_C_PAGE_X, EXO_C_PAGE_Y);
    lv_obj_set_click(heading, false);
    if (subtitle)
    {
        lv_obj_t *hint = lv_label_create(parent, NULL);
        lv_obj_set_style(hint, &s->hint);
        lv_label_set_text(hint, subtitle);
        lv_label_set_long_mode(hint, LV_LABEL_LONG_BREAK);
        lv_obj_set_width(hint, width);
        lv_obj_set_pos(hint, EXO_C_PAGE_X, EXO_C_SUBTITLE_Y);
        lv_obj_set_click(hint, false);
    }
    exo_rule_create(parent, s, EXO_C_PAGE_X, EXO_C_RULE_Y, width);
}

/* A detailed row: label inside the row, description in the help gutter.
 * Both columns start at the same y, which is what makes a menu read as one
 * system instead of a pile of widgets. */
static inline lv_obj_t *exo_detail_row(lv_obj_t *parent, exo_style_set_t *s,
                                       int slot, const char *label,
                                       const char *help, lv_action_t action)
{
    int y = EXO_C_BODY_Y + slot * EXO_C_ROW_STEP;
    lv_obj_t *row = exo_row_create(parent, s, EXO_ROW_ACTION,
                                   EXO_C_PAGE_X, y, EXO_C_ROW_W, EXO_C_ROW_H);
    if (!action)
    {
        lv_obj_set_click(row, false);
        lv_btn_set_state(row, LV_BTN_STATE_INA);
    }
    else
        lv_btn_set_action(row, LV_BTN_ACTION_CLICK, action);
    exo_row_label(row, s, label, EXO_UI_ROW_INSET);
    if (help)
    {
        lv_obj_t *detail = lv_label_create(parent, NULL);
        lv_obj_set_style(detail, &s->hint);
        lv_label_set_recolor(detail, true);
        lv_label_set_text(detail, help);
        lv_label_set_long_mode(detail, LV_LABEL_LONG_BREAK);
        lv_obj_set_width(detail, EXO_C_HELP_W);
        lv_obj_set_pos(detail, EXO_C_HELP_X, y + 3);
        lv_obj_set_click(detail, false);
    }
    return row;
}

/* A value row: label on the left, reading on the right, no action. Used for
 * every read-only metric so it can never be mistaken for a button. */
static inline lv_obj_t *exo_value_row(lv_obj_t *parent, exo_style_set_t *s,
                                      int slot, const char *label, const char *value)
{
    int y = EXO_C_BODY_Y + slot * EXO_C_ROW_STEP;
    lv_obj_t *row = exo_row_create(parent, s, EXO_ROW_VALUE,
                                   EXO_C_PAGE_X, y, EXO_C_ROW_W, EXO_C_ROW_H);
    lv_obj_set_click(row, false);
    exo_row_label(row, s, label, EXO_UI_ROW_INSET);
    if (value)
    {
        lv_obj_t *reading = lv_label_create(row, NULL);
        lv_obj_set_style(reading, &s->hint);
        lv_label_set_text(reading, value);
        lv_obj_align(reading, NULL, LV_ALIGN_IN_RIGHT_MID, -EXO_UI_ROW_INSET, 0);
        lv_obj_set_click(reading, false);
    }
    return row;
}

/* Column-2 navigation row. Same rhythm as the content rows but sized for the
 * narrow rail, so the two columns share one beat. */
static inline lv_obj_t *exo_nav_row(lv_obj_t *parent, exo_style_set_t *s,
                                    int slot, const char *text, bool selected,
                                    lv_action_t action)
{
    int y = slot * EXO_UI_NAVCOL_ROW_STEP;
    lv_obj_t *row = lv_btn_create(parent, NULL);
    lv_btn_set_fit(row, false, false);
    lv_btn_set_layout(row, LV_LAYOUT_OFF);
    lv_btn_set_style(row, LV_BTN_STYLE_REL, &s->normal);
    lv_btn_set_style(row, LV_BTN_STYLE_PR, &s->active);
    lv_btn_set_style(row, LV_BTN_STYLE_TGL_REL, &s->active);
    lv_btn_set_style(row, LV_BTN_STYLE_TGL_PR, &s->active);
    lv_obj_set_size(row, EXO_UI_NAVCOL_W - 8, EXO_UI_NAVCOL_ROW_H);
    lv_obj_set_pos(row, EXO_N_ROW_X, y);
    if (selected) lv_btn_set_state(row, LV_BTN_STATE_TGL_REL);
    if (action) lv_btn_set_action(row, LV_BTN_ACTION_CLICK, action);
    lv_obj_t *label = lv_label_create(row, NULL);
    lv_obj_set_style(label, selected ? &s->nav_active : &s->nav);
    lv_label_set_long_mode(label, LV_LABEL_LONG_DOT);
    lv_obj_set_width(label, EXO_UI_NAVCOL_W - 32);
    lv_label_set_text(label, text);
    lv_obj_align(label, NULL, LV_ALIGN_IN_LEFT_MID, EXO_N_ROW_INSET, 0);
    lv_obj_set_click(label, false);
    return row;
}

/* A vector glyph from a static point array. Callers pass geometry; the
 * stroke style stays central, which is what keeps one icon set coherent. */
static inline void exo_vector_icon(lv_obj_t *parent, exo_style_set_t *s,
                                   const lv_point_t *points, uint16_t count,
                                   int size)
{
    if (!points || !count) return;
    lv_obj_t *line = lv_line_create(parent, NULL);
    lv_line_set_auto_size(line, false);
    lv_obj_set_size(line, size, size);
    lv_obj_set_style(line, &s->icon_stroke);
    lv_line_set_points(line, points, count);
    lv_obj_set_click(line, false);
}

/* ------------------------------------------------------------------ */
/* Column 3: the detail pane.                                          */
/* ------------------------------------------------------------------ */

/* A pane heading. Same band as exo_page_header() but without the page inset,
 * because the pane already starts at its own left edge. */
static inline void exo_pane_header(lv_obj_t *parent, exo_style_set_t *s,
                                   int x, const char *title,
                                   const char *subtitle, int width)
{
    if (title)
    {
        lv_obj_t *heading = lv_label_create(parent, NULL);
        lv_obj_set_style(heading, &s->title);
        lv_label_set_text(heading, title);
        lv_obj_set_pos(heading, x, EXO_D_TITLE_Y);
        lv_obj_set_click(heading, false);
    }
    if (subtitle)
    {
        lv_obj_t *hint = lv_label_create(parent, NULL);
        lv_obj_set_style(hint, &s->hint);
        lv_label_set_text(hint, subtitle);
        lv_label_set_long_mode(hint, LV_LABEL_LONG_BREAK);
        lv_obj_set_width(hint, width);
        lv_obj_set_pos(hint, x, EXO_D_SUBTITLE_Y);
        lv_obj_set_click(hint, false);
    }
    exo_rule_create(parent, s, x, EXO_D_RULE_Y, width);
}

/* A row inside the detail pane: label in the row, help text underneath, so a
 * narrow pane never needs a second help gutter. */
static inline lv_obj_t *exo_pane_row(lv_obj_t *parent, exo_style_set_t *s,
                                     int x, int slot, int width,
                                     const char *label, const char *help,
                                     lv_action_t action)
{
    int y = EXO_D_BODY_Y + slot * EXO_D_ROW_STEP;
    lv_obj_t *row = exo_row_create(parent, s, EXO_ROW_ACTION, x, y,
                                   width, EXO_D_ROW_H);
    if (!action)
    {
        lv_obj_set_click(row, false);
        lv_btn_set_state(row, LV_BTN_STATE_INA);
    }
    else
        lv_btn_set_action(row, LV_BTN_ACTION_CLICK, action);
    exo_row_label(row, s, label, EXO_UI_ROW_INSET);
    if (help)
    {
        lv_obj_t *detail = lv_label_create(row, NULL);
        lv_obj_set_style(detail, &s->hint);
        lv_label_set_recolor(detail, true);
        lv_label_set_text(detail, help);
        lv_label_set_long_mode(detail, LV_LABEL_LONG_DOT);
        lv_obj_set_width(detail, width - EXO_UI_ROW_INSET * 2);
        lv_obj_align(detail, NULL, LV_ALIGN_IN_BOTTOM_LEFT,
                     EXO_UI_ROW_INSET, -6);
        lv_obj_set_click(detail, false);
    }
    return row;
}

/* A read-only reading inside the detail pane. */
static inline lv_obj_t *exo_pane_value(lv_obj_t *parent, exo_style_set_t *s,
                                       int x, int slot, int width,
                                       const char *label, const char *value)
{
    int y = EXO_D_BODY_Y + slot * EXO_D_ROW_STEP;
    lv_obj_t *row = exo_row_create(parent, s, EXO_ROW_VALUE, x, y,
                                   width, EXO_D_ROW_H);
    lv_obj_set_click(row, false);
    exo_row_label(row, s, label, EXO_UI_ROW_INSET);
    if (value)
    {
        lv_obj_t *reading = lv_label_create(row, NULL);
        lv_obj_set_style(reading, &s->hint);
        lv_label_set_text(reading, value);
        lv_obj_align(reading, NULL, LV_ALIGN_IN_RIGHT_MID,
                     -EXO_UI_ROW_INSET, 0);
        lv_obj_set_click(reading, false);
    }
    return row;
}

#endif
