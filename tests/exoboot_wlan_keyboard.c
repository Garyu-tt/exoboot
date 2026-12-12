#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../nyx/nyx_gui/frontend/widgets/wlan_keyboard.h"
int main(void){
    unsigned seen[128]={0};
    for(unsigned p=0;p<WK_PAGES;p++)
        for(unsigned i=0;i<WK_KEYS;i++){
            unsigned char c=wk_key(p,i);
            if(c)seen[c]=1;
            struct wk_preview v={p,0};
            assert(wk_press(&v,i)==!!c&&v.length==!!c);
        }
    for(unsigned c=32;c<=126;c++)assert(seen[c]);
    struct wk_preview p={0,0};char mask[WK_MAX+1];
    for(unsigned i=0;i<WK_MAX;i++)assert(wk_press(&p,0));
    assert(!wk_press(&p,0)&&p.length==WK_MAX);
    wk_mask(&p,mask);assert(strlen(mask)==WK_MAX);
    for(unsigned i=0;i<WK_MAX;i++)assert(mask[i]=='*');
    p.length=0;wk_mask(&p,mask);assert(!mask[0]);
    assert(!wk_key(3,0)&&!wk_key(0,40));
    puts("Keyboard preview: 120 key positions; all 95 printable ASCII characters PASS");
}
