/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "../exoboot/remote/linux_direct14_diagnostic.h"

int main(void)
{
    uint32_t snapshot[LINUX_DIRECT14_SNAPSHOT_WORDS] = { 0 };
    struct linux_direct14_progress progress;

    snapshot[LINUX_DIRECT14_PROGRESS_MAGIC_WORD] =
        LINUX_DIRECT14_PROGRESS_MAGIC;
    snapshot[LINUX_DIRECT14_PROGRESS_SEQUENCE] = 7;
    snapshot[LINUX_DIRECT14_PROGRESS_PHASE_STATUS] = UINT32_C(0x00000603);
    snapshot[LINUX_DIRECT14_PROGRESS_RETIRED] = 8192;
    snapshot[LINUX_DIRECT14_PROGRESS_HEARTBEAT] = (3u << 16) | 11u;
    snapshot[LINUX_DIRECT14_PROGRESS_RIP_LO] = UINT32_C(0x01004200);
    snapshot[LINUX_DIRECT14_PROGRESS_RIP_HI] = 0;
    snapshot[LINUX_DIRECT14_PROGRESS_CRC32C] = linux_direct14_crc32c(
        snapshot + LINUX_DIRECT14_PROGRESS_WORD,
        LINUX_DIRECT14_PROGRESS_WORDS - 1);
    assert(linux_direct14_progress_decode(snapshot,
        LINUX_DIRECT14_SNAPSHOT_WORDS, &progress));
    assert(progress.sequence == 7 && progress.progress_value == 8192 &&
        progress.runner_calls == 3 && progress.heartbeat == 11 &&
        !progress.runner_calls_saturated &&
        progress.rip_lo == UINT32_C(0x01004200));

    snapshot[LINUX_DIRECT14_PROGRESS_HEARTBEAT] =
        (UINT32_C(0xffff) << 16) | 12;
    snapshot[LINUX_DIRECT14_PROGRESS_CRC32C] = linux_direct14_crc32c(
        snapshot + LINUX_DIRECT14_PROGRESS_WORD,
        LINUX_DIRECT14_PROGRESS_WORDS - 1);
    assert(linux_direct14_progress_decode(snapshot,
        LINUX_DIRECT14_SNAPSHOT_WORDS, &progress));
    assert(progress.runner_calls == UINT16_MAX && progress.heartbeat == 12 &&
        progress.runner_calls_saturated);

    snapshot[LINUX_DIRECT14_PROGRESS_RETIRED] ^= 1;
    assert(!linux_direct14_progress_decode(snapshot,
        LINUX_DIRECT14_SNAPSHOT_WORDS, &progress));
    snapshot[LINUX_DIRECT14_PROGRESS_SEQUENCE] = 8;
    snapshot[LINUX_DIRECT14_PROGRESS_PHASE_STATUS] = 17;
    snapshot[LINUX_DIRECT14_PROGRESS_CRC32C] = linux_direct14_crc32c(
        snapshot + LINUX_DIRECT14_PROGRESS_WORD,
        LINUX_DIRECT14_PROGRESS_WORDS - 1);
    assert(!linux_direct14_progress_decode(snapshot,
        LINUX_DIRECT14_SNAPSHOT_WORDS, &progress));
    snapshot[LINUX_DIRECT14_PROGRESS_PHASE_STATUS] = UINT32_C(0x00010001);
    snapshot[LINUX_DIRECT14_PROGRESS_CRC32C] = linux_direct14_crc32c(
        snapshot + LINUX_DIRECT14_PROGRESS_WORD,
        LINUX_DIRECT14_PROGRESS_WORDS - 1);
    assert(!linux_direct14_progress_decode(snapshot,
        LINUX_DIRECT14_SNAPSHOT_WORDS, &progress));
    snapshot[LINUX_DIRECT14_PROGRESS_RETIRED] ^= 1;
    snapshot[LINUX_DIRECT14_PROGRESS_SEQUENCE] = 0;
    snapshot[LINUX_DIRECT14_PROGRESS_CRC32C] = linux_direct14_crc32c(
        snapshot + LINUX_DIRECT14_PROGRESS_WORD,
        LINUX_DIRECT14_PROGRESS_WORDS - 1);
    assert(!linux_direct14_progress_decode(snapshot,
        LINUX_DIRECT14_SNAPSHOT_WORDS, &progress));
    assert(!linux_direct14_progress_decode(NULL,
        LINUX_DIRECT14_SNAPSHOT_WORDS, &progress));

    assert(!linux_direct14_thermal_due(4999, 0));
    assert(linux_direct14_thermal_due(5000, 0));
    assert(!linux_direct14_thermal_due(UINT32_C(0x00000010),
        UINT32_C(0xfffff000)));
    assert(linux_direct14_thermal_due(UINT32_C(0x00000388),
        UINT32_C(0xfffff000)));
    assert(linux_direct14_thermal_sample_allowed(69));
    assert(!linux_direct14_thermal_sample_allowed(70));
    assert(linux_direct14_thermal_pack(41, 55, 49, 235) ==
        UINT32_C(0xeb313729));

    puts("Linux direct profile14 diagnostic contract: PASS");
    return 0;
}
