/* SPDX-License-Identifier: GPL-2.0-only */
/* Host-only tests of a serialized runtime with synthetic entropy. */
#include "utils/includes.h"
#include "utils/common.h"
#include "utils/eloop.h"
#include "../exoboot/core/wlan_supplicant_runtime.h"
#include "../exoboot/core/wlan_supplicant_time.h"
#include "../exoboot/core/wlan_supplicant_memory.h"
#include <assert.h>
static _Alignas(16) uint8_t arena[4096];
static unsigned sample,fail,proof=ER_ALL,calls;
static int start(void *v){(void)v;sample++;return 1;}
static enum er_result poll(void *v){(void)v;return sample==fail?ER_ERROR:ER_DONE;}
static int collect(void *v,unsigned char *p){(void)v;memset(p,1+(sample%251),16);return 1;}
static unsigned evidence(void *v){(void)v;return proof;}
static const struct er_ops ops={start,poll,collect,evidence};
static struct er_provider source={.ops=&ops,.budget=1};
static void fired(void *a,void *b)
{
    (void)a;(void)b;uint8_t r[16];assert(!os_get_random(r,sizeof r));calls++;
}
static void broken(void *a,void *b)
{
    (void)a;(void)b;uint8_t r[16];
    fail=sample+1;assert(os_get_random(r,sizeof r)==-1);
}
static void empty(void){for(size_t i=0;i<sizeof arena;i++)assert(!arena[i]);}
int main(int argc,char **argv)
{
    assert(argc==2);
    unsigned mode=(unsigned)atoi(argv[1]);
    uint64_t t=0,old=0;
    if(!mode){
        for(unsigned i=0;i<128;i++){
            proof=0;
            assert(!wsr_begin(arena,sizeof arena,&source,100,1,&t)&&t==old);
            proof=ER_ALL;
            assert(!wsr_begin(arena,sizeof arena,&source,100,0,&t));
            assert(wsr_begin(arena,sizeof arena,&source,UINT32_MAX-10,1,&t)&&t>old);
            struct os_time wall;
            assert(os_get_time(&wall)==-1&&!wall.sec&&!wall.usec);
            assert(!wso_wall_set(0,0)&&!wso_wall_set(2147483648u,0)&&!wso_wall_set(1700000000u,1000000));
            assert(wso_wall_set(1700000000u,999980)&&!wso_wall_set(1700000001u,0));
            assert(!os_get_time(&wall)&&wall.sec==1700000000u&&wall.usec==999980);
            assert(!wsr_begin(arena,sizeof arena,&source,0,1,&t));
            assert(!wsr_ready(old)&&wsr_poll(old,20,1,1)==-1&&!wsr_end(old,1));
            assert(!wsr_end(t,0)&&wsr_ready(t));
            uint8_t *p=wsm_malloc(32);assert(p);
            assert(!os_get_random(p,32)&&!eloop_register_timeout(0,20,fired,NULL,NULL));
            assert(wsr_poll(t,8,1,1)==0);
            assert(wsr_poll(t,9,1,1)==1&&calls==i+1);
            assert(!os_get_time(&wall)&&wall.sec==1700000001u&&!wall.usec);
            wsm_free(p);assert(wsr_end(t,1)&&!wsr_ready(t));empty();
            old=t;
        }
        puts("Runtime scope: 128 clean generations PASS");return 0;
    }
    assert(wsr_begin(arena,sizeof arena,&source,100,1,&t));
    uint8_t *p=wsm_malloc(32);assert(p);memset(p,0xa5,32);
    switch(mode){
    case 1:
        fail=sample+2;
        assert(os_get_random(p,32)==-1&&!wsr_ready(t));
        for(unsigned i=0;i<32;i++)assert(p[i]==0xa5);
        break;
    case 2:
        assert(wsr_poll(t,100,0,1)==-1&&!wsr_ready(t));break;
    case 3:
        assert(!eloop_register_timeout(1,0,fired,NULL,NULL));
        assert(!wsr_end(t,1)&&!wsr_ready(t)&&wso_active());
        for(unsigned i=0;i<32;i++)assert(p[i]==0xa5);
        assert(eloop_cancel_timeout(fired,NULL,NULL)==1);
        break;
    case 4:
        wsm_free(p+1);assert(!wsr_ready(t));break;
    case 5:
        proof=0;assert(os_get_random(p,32)==-1&&!wsr_ready(t));break;
    case 6:
        assert(os_get_random(p,65)==-1&&!wsr_ready(t));break;
    case 7:
        assert(!eloop_register_timeout(0,0,broken,NULL,NULL));
        assert(!eloop_register_timeout(0,0,fired,NULL,NULL));
        assert(wsr_poll(t,100,1,64)==-1&&!wsr_ready(t)&&!calls);
        assert(eloop_cancel_timeout(fired,NULL,NULL)==1);break;
    default:assert(0);
    }
    wsm_free(p);assert(!wsr_end(t,1)&&!wso_active());empty();
    assert(!wsr_begin(arena,sizeof arena,&source,0,1,&old));
    printf("Runtime scope fault %u PASS\n",mode);
    return 0;
}
