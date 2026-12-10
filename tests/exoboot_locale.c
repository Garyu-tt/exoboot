#include "../exoboot/ui/locale.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
int main(void){
 for(unsigned i=0;i<EXO_TEXT_COUNT;i++){
    assert(*exo_text(EXO_LANG_EN,i));assert(*exo_text(EXO_LANG_RU,i));
    assert(!strcmp(exo_text((enum exo_lang)99,i),exo_text(EXO_LANG_EN,i)));
 }
 assert(EXO_TEXT_COUNT==12);
 assert(!strcmp(exo_text(EXO_LANG_RU,EXO_TEXT_OVERVIEW),"\xd0\x9e\xd0\xb1\xd0\xb7\xd0\xbe\xd1\x80"));
 assert(!*exo_text(EXO_LANG_EN,EXO_TEXT_COUNT));
 puts("EXO locale catalog PASS");
}
