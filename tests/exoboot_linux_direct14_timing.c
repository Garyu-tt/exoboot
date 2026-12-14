/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../exoboot/remote/linux_direct14_assets.h"
#include "../exoboot/remote/linux_direct15_timing.h"
static void put(uint32_t *p,unsigned i,uint64_t v){
    p[9+i*2]=(uint32_t)v;p[10+i*2]=(uint32_t)(v>>32);
}
int main(void){
    uint32_t r[137]={0},p[40]={0};
    memcpy(r,linux_direct14_expected_report,sizeof linux_direct14_expected_report);
    assert(linux_direct14_write_inputs(r,137));
    r[120]=5;r[121]=12;r[129]=0xf0000;r[130]=0xef000;r[131]=0x10000;
    r[132]=1;r[134]=1;r[135]=r[86];r[136]=LINUX_DIRECT14_STOP_VALUE;
    assert(linux_direct14_verify_snapshot_content(r,137));
    p[0]=LD15_PROFILE_MAGIC;p[1]=1;p[2]=40;p[3]=1;p[4]=r[86];
    p[5]=LD15_PROFILE_BUS_MAGIC;p[6]=1;p[7]=136;
    put(p,0,r[11]);put(p,1,r[9]);put(p,2,100);put(p,3,90);
    put(p,4,90);put(p,5,10);put(p,6,10);put(p,7,1280);
    put(p,8,2);put(p,9,10);put(p,10,90);put(p,11,8);
    put(p,12,1024);put(p,13,8);put(p,14,1024);
    p[39]=linux_direct14_crc32c(p,39);
    assert(ld15_profile_valid(p,40,r,137));
    uint32_t t[25]={LD15_TIMING_MAGIC,1,25,1,r[86],1000000,0,0,
        100,0,10,0,200,0,10,0,300,0,100,0,400,0,100,0,0};
    t[24]=linux_direct14_crc32c(t,24);
    assert(ld15_timing_valid(t,r,p));
    for(unsigned i=0;i<25;i++)for(unsigned bit=0;bit<32;bit++){
        t[i]^=UINT32_C(1)<<bit;
        assert(!ld15_timing_valid(t,r,p));
        t[i]^=UINT32_C(1)<<bit;
    }
    t[18]=99;t[24]=linux_direct14_crc32c(t,24);
    assert(!ld15_timing_valid(t,r,p));
    t[18]=100;t[14]=9;t[24]=linux_direct14_crc32c(t,24);
    assert(!ld15_timing_valid(t,r,p));
    t[14]=10;t[22]=99;t[24]=linux_direct14_crc32c(t,24);
    assert(!ld15_timing_valid(t,r,p));
    t[22]=100;t[8]=UINT32_MAX;t[9]=UINT32_MAX;t[24]=linux_direct14_crc32c(t,24);
    assert(!ld15_timing_valid(t,r,p));
    assert(!strcmp(LINUX_DIRECT14_RUNTIME_PATH,"skrillex/linux-direct-elf4-native-timed.bin"));
    assert(linux_direct14_runtime_sha256[0]==0xec && linux_direct14_runtime_sha256[31]==0x2c);
    puts("PASS: 800 bit flips, counter mismatch, overflow, distinct timed asset");
    return 0;
}
