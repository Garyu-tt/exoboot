/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_ASMODEUS_TELEMETRY_H
#define EXO_ASMODEUS_TELEMETRY_H
#include "telemetry_registry.h"

/* Read-only projection of the existing Nyx registry. No sampler, I/O, or
 * policy owner. Consume only on the serialized registry-owner thread. */
#define AS_TEL_ROWS(X) \
    X(SOC_CENTIC, EXO_TM_SOC_CENTIC) \
    X(PCB_C, EXO_TM_PCB_C) \
    X(CPU_KHZ, EXO_TM_CPU_KHZ) \
    X(SCLK_KHZ, EXO_TM_SCLK_KHZ) \
    X(EMC_KHZ, EXO_TM_EMC_KHZ) \
    X(FAN_PERCENT, EXO_TM_FAN_PERCENT) \
    X(FAN_RPM, EXO_TM_FAN_RPM) \
    X(BAT_MV, EXO_TM_BAT_MV) \
    X(BAT_UA, EXO_TM_BAT_UA) \
    X(BAT_MW, EXO_TM_BAT_MW) \
    X(GPU_KHZ, EXO_TM_COUNT)

enum as_tel_id {
#define AS_TEL_ENUM(name, source) AS_TEL_##name,
    AS_TEL_ROWS(AS_TEL_ENUM)
#undef AS_TEL_ENUM
    AS_TEL_COUNT
};
struct as_tel_view {
    uint32_t generation, observed_at_ms;
    struct exo_tm_sample metric[AS_TEL_COUNT];
};
static inline struct as_tel_view as_tel_read(const struct exo_tm_registry *registry,
    uint32_t now)
{
    struct as_tel_view v = {0};
    v.generation = registry ? registry->generation : 0;
    v.observed_at_ms = now;
#define AS_TEL_READ(name, source) v.metric[AS_TEL_##name] = exo_tm_read(registry, source, now);
    AS_TEL_ROWS(AS_TEL_READ)
#undef AS_TEL_READ
    return v;
}
#endif
