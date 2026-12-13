/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "../exoboot/remote/linux_direct14_assets.h"
#include "../exoboot/remote/linux_direct14_diagnostic.h"
#include "../exoboot/remote/linux_direct14_lab.h"

static void make_progress(uint32_t *snapshot, uint32_t phase)
{
    memset(snapshot, 0,
        LINUX_DIRECT14_SNAPSHOT_WORDS * sizeof snapshot[0]);
    snapshot[LINUX_DIRECT14_PROGRESS_MAGIC_WORD] =
        LINUX_DIRECT14_PROGRESS_MAGIC;
    snapshot[LINUX_DIRECT14_PROGRESS_SEQUENCE] = 1;
    snapshot[LINUX_DIRECT14_PROGRESS_PHASE_STATUS] = phase;
    snapshot[LINUX_DIRECT14_PROGRESS_VALUE] = UINT32_C(0x80803519);
    snapshot[LINUX_DIRECT14_PROGRESS_HEARTBEAT] =
        (UINT32_C(0x00ff) << 16) | UINT32_C(0x1835);
    snapshot[LINUX_DIRECT14_PROGRESS_RIP_LO] = UINT32_C(0xb0208000);
    snapshot[LINUX_DIRECT14_PROGRESS_CRC32C] = linux_direct14_crc32c(
        snapshot + LINUX_DIRECT14_PROGRESS_WORD,
        LINUX_DIRECT14_PROGRESS_WORDS - 1);
}

int main(void)
{
    uint32_t snapshot[LINUX_DIRECT14_SNAPSHOT_WORDS];
    struct linux_direct14_progress progress;

#if defined(EXO_R228_PROFILE14_CACHE_MMU)
    assert(LINUX_DIRECT14_LAB_VERSION == 3);
    assert(LINUX_DIRECT14_DIAGNOSTIC_VERSION == 3);
    assert(LINUX_DIRECT14_PROGRESS_PHASE_MAX == 19);
    assert(!strcmp(LINUX_DIRECT14_RUNTIME_PATH,
        "skrillex/linux-direct-elf4-cache-v3.bin"));
    assert(!strcmp(LINUX_DIRECT14_RUNTIME_PART_PATH,
        "skrillex/linux-direct-elf4-cache-v3.bin.part"));
    static const uint8_t expected_runtime_sha256[32] = {
        0x16,0x47,0xf1,0x5b,0xe6,0x0a,0x54,0xeb,
        0x9a,0x39,0x2e,0x85,0x6d,0x79,0x30,0xcf,
        0x46,0x49,0x25,0x98,0xa7,0xcc,0xa6,0x97,
        0x67,0x58,0x2e,0xa9,0x86,0x73,0x4c,0xc2
    };
    assert(!memcmp(linux_direct14_runtime_sha256,
        expected_runtime_sha256, sizeof expected_runtime_sha256));

    make_progress(snapshot, LINUX_DIRECT14_PROGRESS_MMU_BEGIN);
    assert(linux_direct14_progress_decode(snapshot,
        LINUX_DIRECT14_SNAPSHOT_WORDS, &progress));
    make_progress(snapshot, LINUX_DIRECT14_PROGRESS_MMU_FAILED);
    assert(linux_direct14_progress_decode(snapshot,
        LINUX_DIRECT14_SNAPSHOT_WORDS, &progress));
#elif defined(EXO_R228_PROFILE14_DIAGNOSTIC)
    assert(LINUX_DIRECT14_LAB_VERSION == 2);
    assert(LINUX_DIRECT14_DIAGNOSTIC_VERSION == 2);
    assert(LINUX_DIRECT14_PROGRESS_PHASE_MAX == 16);
    assert(!strcmp(LINUX_DIRECT14_RUNTIME_PATH,
        "skrillex/linux-direct-elf4-progress-v2.bin"));
    assert(!strcmp(LINUX_DIRECT14_RUNTIME_PART_PATH,
        "skrillex/linux-direct-elf4-progress-v2.bin.part"));
    make_progress(snapshot, LINUX_DIRECT14_PROGRESS_MMU_BEGIN);
    assert(!linux_direct14_progress_decode(snapshot,
        LINUX_DIRECT14_SNAPSHOT_WORDS, &progress));
#else
#error "compile this contract with a diagnostic or cache/MMU selector"
#endif

    make_progress(snapshot, 20);
    assert(!linux_direct14_progress_decode(snapshot,
        LINUX_DIRECT14_SNAPSHOT_WORDS, &progress));
    make_progress(snapshot, 1);
    snapshot[LINUX_DIRECT14_PROGRESS_PHASE_STATUS] |= UINT32_C(0x00010000);
    snapshot[LINUX_DIRECT14_PROGRESS_CRC32C] = linux_direct14_crc32c(
        snapshot + LINUX_DIRECT14_PROGRESS_WORD,
        LINUX_DIRECT14_PROGRESS_WORDS - 1);
    assert(!linux_direct14_progress_decode(snapshot,
        LINUX_DIRECT14_SNAPSHOT_WORDS, &progress));

    puts("Linux direct profile14 cache/MMU isolation: PASS");
    return 0;
}
