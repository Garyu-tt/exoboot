/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_LINUX_DIRECT14_DIAGNOSTIC_H
#define EXOBOOT_LINUX_DIRECT14_DIAGNOSTIC_H

#include <stddef.h>
#include <stdint.h>

#include "linux_direct14.h"

enum {
#if defined(EXO_R228_PROFILE15_NATIVE)
    LINUX_DIRECT14_DIAGNOSTIC_VERSION = 4,
    LINUX_DIRECT14_PROGRESS_PHASE_MAX = 19,
#elif defined(EXO_R228_PROFILE14_CACHE_MMU)
    LINUX_DIRECT14_DIAGNOSTIC_VERSION = 3,
    LINUX_DIRECT14_PROGRESS_PHASE_MAX = 19,
#else
    LINUX_DIRECT14_DIAGNOSTIC_VERSION = 2,
    LINUX_DIRECT14_PROGRESS_PHASE_MAX = 16,
#endif
    LINUX_DIRECT14_DIAGNOSTIC_FAN_DUTY = 235,
    LINUX_DIRECT14_DIAGNOSTIC_THERMAL_PERIOD_MS = 5000,
    /* Conservative project cutoff, not a Tegra210 silicon limit. */
    LINUX_DIRECT14_DIAGNOSTIC_THERMAL_LIMIT_C = 70,
    LINUX_DIRECT14_DIAGNOSTIC_ERROR_FAN_ARM = 25,
    LINUX_DIRECT14_DIAGNOSTIC_ERROR_THERMAL_SENSOR = 26,
    LINUX_DIRECT14_DIAGNOSTIC_ERROR_THERMAL_LIMIT = 27,
    LINUX_DIRECT14_PROGRESS_WORD = 88,
    LINUX_DIRECT14_PROGRESS_WORDS = 8,
    LINUX_DIRECT14_PROGRESS_CRC_WORD = 95
};

enum linux_direct14_cache_mmu_phase {
    LINUX_DIRECT14_PROGRESS_MMU_BEGIN = 17,
    LINUX_DIRECT14_PROGRESS_MMU_READY = 18,
    LINUX_DIRECT14_PROGRESS_MMU_FAILED = 19
};

#define LINUX_DIRECT14_PROGRESS_MAGIC UINT32_C(0x3250444c) /* "LDP2" */

enum linux_direct14_diagnostic_thermal_flag {
    LINUX_DIRECT14_DIAGNOSTIC_FAN_ARMED = 1u << 0,
    LINUX_DIRECT14_DIAGNOSTIC_THERMAL_SAMPLED = 1u << 1,
    LINUX_DIRECT14_DIAGNOSTIC_THERMAL_ABORTED = 1u << 2
};

enum linux_direct14_progress_index {
    LINUX_DIRECT14_PROGRESS_MAGIC_WORD = 88,
    LINUX_DIRECT14_PROGRESS_SEQUENCE = 89,
    LINUX_DIRECT14_PROGRESS_PHASE_STATUS = 90,
    LINUX_DIRECT14_PROGRESS_VALUE = 91,
    LINUX_DIRECT14_PROGRESS_RETIRED = LINUX_DIRECT14_PROGRESS_VALUE,
    LINUX_DIRECT14_PROGRESS_HEARTBEAT = 92,
    LINUX_DIRECT14_PROGRESS_RIP_LO = 93,
    LINUX_DIRECT14_PROGRESS_RIP_HI = 94,
    LINUX_DIRECT14_PROGRESS_CRC32C = 95
};

struct linux_direct14_progress {
    uint32_t sequence;
    uint32_t phase_status;
    uint32_t progress_value;
    uint32_t runner_calls;
    uint32_t heartbeat;
    uint32_t runner_calls_saturated;
    uint32_t rip_lo;
    uint32_t rip_hi;
};

/* Diagnostic evidence is deliberately separate from the strict PASS
 * verifier.  A valid record can explain a timeout but can never elevate it. */
static inline int linux_direct14_progress_decode(const uint32_t *snapshot,
    size_t words, struct linux_direct14_progress *progress)
{
    if (!snapshot || !progress || words != LINUX_DIRECT14_SNAPSHOT_WORDS ||
        snapshot[LINUX_DIRECT14_PROGRESS_MAGIC_WORD] !=
            LINUX_DIRECT14_PROGRESS_MAGIC ||
        !snapshot[LINUX_DIRECT14_PROGRESS_SEQUENCE] ||
        linux_direct14_crc32c(snapshot + LINUX_DIRECT14_PROGRESS_WORD,
            LINUX_DIRECT14_PROGRESS_WORDS - 1) !=
                snapshot[LINUX_DIRECT14_PROGRESS_CRC32C])
        return 0;
    uint32_t phase_status =
        snapshot[LINUX_DIRECT14_PROGRESS_PHASE_STATUS];
    uint32_t phase = phase_status & 0xffu;
    if ((phase_status & UINT32_C(0xffff0000)) || !phase ||
        phase > LINUX_DIRECT14_PROGRESS_PHASE_MAX)
        return 0;
    progress->sequence = snapshot[LINUX_DIRECT14_PROGRESS_SEQUENCE];
    progress->phase_status = snapshot[LINUX_DIRECT14_PROGRESS_PHASE_STATUS];
    progress->progress_value = snapshot[LINUX_DIRECT14_PROGRESS_VALUE];
    uint32_t packed = snapshot[LINUX_DIRECT14_PROGRESS_HEARTBEAT];
    progress->runner_calls = packed >> 16;
    progress->heartbeat = packed & UINT32_C(0xffff);
    progress->runner_calls_saturated =
        progress->runner_calls == UINT16_MAX;
    progress->rip_lo = snapshot[LINUX_DIRECT14_PROGRESS_RIP_LO];
    progress->rip_hi = snapshot[LINUX_DIRECT14_PROGRESS_RIP_HI];
    return 1;
}

/* Unsigned subtraction keeps a fixed interval correct across a 32-bit timer
 * wrap as long as the interval is less than 2^31 milliseconds. */
static inline int linux_direct14_thermal_due(uint32_t now,
    uint32_t previous)
{
    return (uint32_t)(now - previous) >=
        LINUX_DIRECT14_DIAGNOSTIC_THERMAL_PERIOD_MS;
}

static inline int linux_direct14_thermal_sample_allowed(uint32_t temp_c)
{
    return temp_c < LINUX_DIRECT14_DIAGNOSTIC_THERMAL_LIMIT_C;
}

static inline uint32_t linux_direct14_thermal_pack(uint32_t start,
    uint32_t maximum, uint32_t last, uint32_t duty)
{
    return (start & 0xffu) | ((maximum & 0xffu) << 8) |
        ((last & 0xffu) << 16) | ((duty & 0xffu) << 24);
}

#endif
