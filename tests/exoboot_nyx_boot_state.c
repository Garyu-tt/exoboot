#include <assert.h>
#include "../exoboot/core/nyx_boot_state.h"
int main(void){
    struct nb_state a={0},b={0},c={0};uint8_t hash[32]={1},other[32]={2};
    assert(nb_latest(&a,&b)==-1);
    assert(nb_prepare(&a,0,hash)&&nb_valid(&a)&&a.pending&&a.failures==0);
    assert(nb_prepare(&b,&a,hash)&&b.failures==1&&b.seq==2);
    assert(nb_latest(&a,&b)==1);
    assert(!nb_prepare(&c,&b,hash));
    assert(nb_prepare(&c,&b,other)&&c.failures==0&&c.seq==3);
    assert(!nb_confirm(&c,&b,&a));
    assert(nb_confirm(&c,&b,&b)&&!c.pending&&!c.failures&&c.seq==3);
    assert(nb_prepare(&a,&c,hash)&&a.failures==0&&a.seq==4);
    assert(nb_latest(&a,&c)==0);
    a.checksum^=1;assert(nb_latest(&a,&c)==1);
    a=c;assert(nb_latest(&a,&c)==-2);
    c.seq=UINT32_MAX;c.checksum=nb_checksum(&c);
    assert(!nb_prepare(&a,&c,hash));assert(!nb_confirm(&a,&c,&c));
    return 0;
}
