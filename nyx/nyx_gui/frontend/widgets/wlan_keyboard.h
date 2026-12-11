/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_WLAN_KEYBOARD_H
#define EXO_WLAN_KEYBOARD_H
#define WK_KEYS 40u
#define WK_MAX 64u
enum { WK_LOWER, WK_UPPER, WK_SYMBOLS, WK_PAGES };
/* Preview stores only a count; never credential bytes. */
struct wk_preview { unsigned page,length; };
static inline char wk_key(unsigned page,unsigned index)
{
    static const char *const pages[WK_PAGES]={
        "1234567890qwertyuiopasdfghjkl zxcvbnm,.-",
        "1234567890QWERTYUIOPASDFGHJKL ZXCVBNM,.-",
        "!\"#$%&'()*+,-./:;<=>?@[\\]^_`{|}~ "
    };
    if(page>=WK_PAGES||index>=WK_KEYS)return 0;
    const char *keys=pages[page];
    for(unsigned i=0;i<=index;i++)if(!keys[i])return 0;
    return keys[index];
}
static inline int wk_press(struct wk_preview *p,unsigned index)
{
    if(!p||p->length>=WK_MAX||!wk_key(p->page,index))return 0;
    p->length++;return 1;
}
static inline void wk_mask(const struct wk_preview *p,char out[WK_MAX+1])
{
    unsigned n=p&&p->length<=WK_MAX?p->length:0;
    for(unsigned i=0;i<n;i++)out[i]='*';
    out[n]=0;
}
#endif
