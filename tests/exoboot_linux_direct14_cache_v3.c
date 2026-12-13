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
        (UINT32_C(0x44ff) << 16) | UINT32_C(0x1835);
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
        0xfc,0x39,0x6a,0x9f,0x7a,0xda,0xe0,0x1b,
        0x34,0x0d,0xcc,0x32,0xc7,0x65,0xae,0x4b,
        0xb3,0xac,0x59,0x95,0x32,0xfc,0x4b,0xd2,
        0xa5,0x07,0xca,0x36,0x12,0x26,0xa9,0x0e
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
