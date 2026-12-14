/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_LINUX_DIRECT15_PROFILE_H
#define EXOBOOT_LINUX_DIRECT15_PROFILE_H
#include "linux_direct14.h"

#define LD15_PROFILE_OFFSET 0x400u
#define LD15_PROFILE_WORDS 40u
#define LD15_PROFILE_MAGIC UINT32_C(0x3150444c)
#define LD15_PROFILE_BUS_MAGIC UINT32_C(0x31504653)
_Static_assert(LD15_PROFILE_OFFSET >= LINUX_DIRECT14_SNAPSHOT_BYTES,
    "profile overlaps legacy receipt");
_Static_assert(LD15_PROFILE_OFFSET + LD15_PROFILE_WORDS*4u <= 0x1000u,
    "profile exceeds mailbox page");

static inline uint64_t ld15_profile_counter(const uint32_t *p,unsigned index)
{
    return (uint64_t)p[9+index*2] | ((uint64_t)p[10+index*2]<<32);
}

/* Called only after checked CPU stop and final BPMP cache invalidation.
 * Reject saturated or inconsistent data; do not weaken legacy verdict. */
static inline int ld15_profile_valid(const uint32_t *p,size_t n,
    const uint32_t *report,size_t words)
{
    if(!p || n!=LD15_PROFILE_WORDS ||
        !linux_direct14_verify_snapshot_content(report,words) ||
        report[13]!=1 || p[0]!=LD15_PROFILE_MAGIC || p[1]!=1 ||
        p[2]!=LD15_PROFILE_WORDS || p[3]!=report[15] ||
        p[3]!=report[100] || p[4]!=report[86] ||
        p[5]!=LD15_PROFILE_BUS_MAGIC || p[6]!=1 || p[7]!=136 ||
        p[8]!=0 || linux_direct14_crc32c(p,39)!=p[39])
        return 0;
    uint64_t v[15];
    for(unsigned i=0;i<15;i++)v[i]=ld15_profile_counter(p,i);
    uint64_t retired=(uint64_t)report[9]|((uint64_t)report[10]<<32);
    if(!retired || !v[0] || v[0]!=report[11] || v[1]!=retired ||
        v[3]>v[4] || v[6]>v[5] || v[8]>v[5] ||
        v[4]>UINT64_MAX-v[5] || v[9]>UINT64_MAX-v[10] ||
        v[2]>v[4]+v[5] || v[9]+v[10]>v[4]+v[5] ||
        v[6]>UINT64_MAX/65536u || v[7]>v[6]*65536u ||
        v[11]>v[13] || v[13]>128 ||
        v[12]<v[11] || v[12]>v[11]*65536u ||
        v[14]<v[13] || v[14]>v[13]*65536u || v[12]>v[14])
        return 0;
    return 1;
}
#endif
