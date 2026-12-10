/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_UI_LOCALE_H
#define EXO_UI_LOCALE_H
/* Stable catalog IDs; rendering must wait for Cyrillic font support. */
enum exo_lang { EXO_LANG_EN=0, EXO_LANG_RU=1 };
#define EXO_NAV_STRINGS(X) \
 X(OVERVIEW,"Overview","\u041e\u0431\u0437\u043e\u0440") \
 X(BOOT,"Boot","\u0417\u0430\u0433\u0440\u0443\u0437\u043a\u0430") \
 X(SETUP,"Setup","\u041d\u0430\u0441\u0442\u0440\u043e\u0439\u043a\u0438") \
 X(HARDWARE,"Hardware","\u0416\u0435\u043b\u0435\u0437\u043e") \
 X(STORAGE,"Storage","\u041d\u0430\u043a\u043e\u043f\u0438\u0442\u0435\u043b\u0438") \
 X(VIRTUAL,"Virtual","\u0412\u0438\u0440\u0442\u0443\u0430\u043b\u044c\u043d\u044b\u0435") \
 X(USB,"USB","USB") \
 X(REMOTE,"Remote","\u0423\u043f\u0440\u0430\u0432\u043b\u0435\u043d\u0438\u0435") \
 X(MAINTENANCE,"Maintenance","\u0421\u0435\u0440\u0432\u0438\u0441") \
 X(RECOVERY,"Recovery","\u0412\u043e\u0441\u0441\u0442\u0430\u043d\u043e\u0432\u043b\u0435\u043d\u0438\u0435") \
 X(ABOUT,"About","\u041e \u0441\u0438\u0441\u0442\u0435\u043c\u0435") \
 X(EXIT,"Exit","\u0412\u044b\u0445\u043e\u0434")
#define EXO_ID(id,en,ru) EXO_TEXT_##id,
enum exo_text_id { EXO_NAV_STRINGS(EXO_ID) EXO_TEXT_COUNT };
#undef EXO_ID
static inline const char *exo_text(enum exo_lang lang,unsigned id){
#define EXO_PAIR(id,en,ru) {en,ru},
    static const char *const catalog[][2]={EXO_NAV_STRINGS(EXO_PAIR)};
#undef EXO_PAIR
    if(id>=EXO_TEXT_COUNT)return "";
    return catalog[id][lang==EXO_LANG_RU?1:0];
}
#endif
