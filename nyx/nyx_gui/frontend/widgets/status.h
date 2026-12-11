/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_WIDGET_STATUS_H
#define EXO_WIDGET_STATUS_H
#include <exo_ui_theme.h>

enum exo_status_kind {
    EXO_STATUS_NEUTRAL, EXO_STATUS_BUSY, EXO_STATUS_ACTIVE,
    EXO_STATUS_WARNING, EXO_STATUS_UNAVAILABLE, EXO_STATUS_COUNT
};

/* Status is explicitly supplied by the producer, never guessed from text. */
static inline void exo_status_set(lv_obj_t *label, enum exo_status_kind kind,
                                  const char *message)
{
    static lv_style_t styles[EXO_STATUS_COUNT];
    static bool ready;
    if (!label) return;
    if ((unsigned)kind >= EXO_STATUS_COUNT) kind = EXO_STATUS_NEUTRAL;
    if (!ready)
    {
        static const unsigned colors[EXO_STATUS_COUNT] = {
            EXO_MUTED, EXO_ACCENT, 0x82D9B2, 0xFFBF69, EXO_DISABLED_TEXT
        };
        for (unsigned i = 0; i < EXO_STATUS_COUNT; ++i)
        {
            lv_style_copy(&styles[i], &lv_style_plain);
            styles[i].text.font = &interui_20;
            styles[i].text.color = LV_COLOR_HEX(colors[i]);
            styles[i].body.opa = LV_OPA_TRANSP;
        }
        ready = true;
    }
    lv_obj_set_style(label, &styles[kind]);
    lv_label_set_text(label, message); /* Copy: caller may pass a stack buffer. */
}
#endif
