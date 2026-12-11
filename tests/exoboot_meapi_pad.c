#include <assert.h>
#include "../exoboot/remote/meapi_pad.h"
int main(void){
    struct meapi_pad p={0};uint8_t q[32]={0};
    exo_cmd_put(q,0x209);exo_cmd_put(q+4,8);
    for(unsigned i=0;i<4;i++)exo_cmd_put(q+8+4*i,2048+i);
    exo_cmd_put(q+24,255);exo_cmd_put(q+28,127);
    assert(mp_set(&p,q,32,0xffffff80u));assert(p.buttons==8&&p.axes[3]==2051&&p.triggers[0]==255);
    assert(mp_live(&p,0x79u));assert(!mp_live(&p,0x7au));assert(!p.buttons);
    assert(!mp_set(&p,q,31,0));
    exo_cmd_put(q+4,1u<<14);assert(!mp_set(&p,q,32,0));
    exo_cmd_put(q+4,0);exo_cmd_put(q+8,4096);assert(!mp_set(&p,q,32,0));
    exo_cmd_put(q+8,4095);exo_cmd_put(q+28,256);assert(!mp_set(&p,q,32,0));
    exo_cmd_put(q+28,0);assert(mp_set(&p,q,32,100));
    assert(mp_live(&p,349));assert(!mp_live(&p,350));
    assert(mp_set(&p,q,32,0));mp_clear(&p);assert(!mp_live(&p,0));
    return 0;
}
