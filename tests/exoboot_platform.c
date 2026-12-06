/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/core/platform.h"
int main(void)
{
    struct exo_platform_report r={0};
    struct exo_platform_request q={EXO_PROFILE_NATIVE,0,0,0,0};
    assert(exo_platform_check(&q,0,&r)==0);
    q.skrillex_enabled=1;assert(exo_platform_check(&q,0,&r)==EXO_PLATFORM_INVALID);
    q=(struct exo_platform_request){EXO_PROFILE_X64_PC,EXO_MEDIUM_ISO,1,2,UINT64_C(2147483648)};
    struct exo_platform_host h={0,0,0};
    assert(exo_platform_check(&q,&h,&r)==EXO_PLATFORM_UNAVAILABLE);
    assert(r.missing_all==(EXO_PC_REQUIRED|EXO_CAP_OPTICAL)&&r.missing_storage_any==EXO_PC_STORAGE);
    assert(r.insufficient_cpu&&r.insufficient_ram);
    h=(struct exo_platform_host){EXO_PC_REQUIRED|EXO_CAP_STORAGE_NVME,4,UINT64_C(3221225472)};
    assert(exo_platform_check(&q,&h,&r)==EXO_PLATFORM_UNAVAILABLE&&r.missing_all==EXO_CAP_OPTICAL);
    q.medium=EXO_MEDIUM_DISK;assert(exo_platform_check(&q,&h,&r)==0);
    q.medium=EXO_MEDIUM_ISO;h.verified_caps|=EXO_CAP_OPTICAL;
    assert(exo_platform_check(&q,&h,&r)==0);
    h.verified_caps &= ~EXO_CAP_CPU_X64;
    assert(exo_platform_check(&q,&h,&r)==EXO_PLATFORM_UNAVAILABLE&&r.missing_all==EXO_CAP_CPU_X64);
    h.verified_caps=EXO_ARM_REQUIRED|EXO_CAP_STORAGE_VIRTIO|EXO_CAP_OPTICAL;
    q.profile=EXO_PROFILE_ARM64;assert(exo_platform_check(&q,&h,&r)==0);
    q.ram_bytes=UINT64_MAX;assert(exo_platform_check(&q,&h,&r)==EXO_PLATFORM_UNAVAILABLE&&r.insufficient_ram);
    q.vcpus=0;assert(exo_platform_check(&q,&h,&r)==EXO_PLATFORM_INVALID);
    q.vcpus=1;q.profile=(enum exo_profile)99;
    assert(exo_platform_check(&q,&h,&r)==EXO_PLATFORM_INVALID);
    puts("Exoboot platform capability gate PASS");return 0;
}
