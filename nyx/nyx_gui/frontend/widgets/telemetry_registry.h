/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_TELEMETRY_REGISTRY_H
#define EXO_TELEMETRY_REGISTRY_H
#include <stdint.h>

#define EXO_TM_NA INT32_MIN
#define EXO_TM_HISTORY 60u
/* Stable identifiers for consumers. Values use explicit integer units. */
enum exo_tm_id {
    EXO_TM_SOC_CENTIC, EXO_TM_BAT_MV, EXO_TM_BAT_UA,
    EXO_TM_BAT_MW, EXO_TM_UI_US, EXO_TM_PCB_C,
    EXO_TM_CPU_KHZ, EXO_TM_SCLK_KHZ, EXO_TM_EMC_KHZ,
    EXO_TM_FAN_PERCENT, EXO_TM_FAN_RPM, EXO_TM_HEAP_USED_KIB,
    EXO_TM_HEAP_SPAN_KIB, EXO_TM_DRAM_CONFIG_MIB, EXO_TM_VPR_MIB,
    EXO_TM_SD_MIB, EXO_TM_EMMC_MIB, EXO_TM_SD_READ_KIB_S,
    EXO_TM_SD_WRITE_KIB_S, EXO_TM_EMMC_READ_KIB_S, EXO_TM_EMMC_WRITE_KIB_S,
    EXO_TM_USB_RX_B_S, EXO_TM_USB_TX_B_S, EXO_TM_USB_ERRORS,
    EXO_TM_SAMPLER_LAST_US, EXO_TM_SAMPLER_PEAK_US, EXO_TM_SAMPLER_OVERRUNS,
    EXO_TM_ACTMON_CPU_COUNT, EXO_TM_ACTMON_MC_COUNT, EXO_TM_STATUS_DUTY_PPM,
    EXO_TM_ACTMON_BPMP_COUNT,
    EXO_TM_COUNT
};
enum exo_tm_state { EXO_TM_UNOBSERVED, EXO_TM_VALID, EXO_TM_FAILED, EXO_TM_STALE };
struct exo_tm_sample { uint32_t at_ms; int32_t value; uint32_t state; };
struct exo_tm_series {
    struct exo_tm_sample sample[EXO_TM_HISTORY];
    unsigned next, count;
};
struct exo_tm_registry {
    struct exo_tm_series metric[EXO_TM_COUNT];
    uint32_t generation; /* Publication epoch; zero reserved for first-page requests. */
};

static inline uint32_t exo_tm_interval(unsigned id)
{
    switch (id) {
    case EXO_TM_PCB_C: return 10000u;
    case EXO_TM_CPU_KHZ: case EXO_TM_SCLK_KHZ: case EXO_TM_EMC_KHZ:
        return 15000u;
    default: return 5000u;
    }
}
static inline struct exo_tm_sample exo_tm_latest(const struct exo_tm_registry *r, unsigned id)
{
    const struct exo_tm_sample absent = {0, EXO_TM_NA, EXO_TM_UNOBSERVED};
    if (!r || id >= EXO_TM_COUNT || !r->metric[id].count) return absent;
    const struct exo_tm_series *s = &r->metric[id];
    return s->sample[(s->next + EXO_TM_HISTORY - 1u) % EXO_TM_HISTORY];
}
static inline int exo_tm_due(const struct exo_tm_registry *r, unsigned id, uint32_t now)
{
    if (!r || id >= EXO_TM_COUNT) return 0;
    struct exo_tm_sample s = exo_tm_latest(r, id);
    return s.state == EXO_TM_UNOBSERVED || now - s.at_ms >= exo_tm_interval(id);
}
static inline void exo_tm_publish(struct exo_tm_registry *r, unsigned id, uint32_t now, int32_t value)
{
    if (!r || id >= EXO_TM_COUNT) return;
    struct exo_tm_series *s = &r->metric[id];
    struct exo_tm_sample v = {now, value, value == EXO_TM_NA ? EXO_TM_FAILED : EXO_TM_VALID};
    s->sample[s->next] = v;
    s->next = (s->next + 1u) % EXO_TM_HISTORY;
    if (s->count < EXO_TM_HISTORY) ++s->count;
    if (++r->generation == 0) ++r->generation;
}
static inline struct exo_tm_sample exo_tm_read(const struct exo_tm_registry *r, unsigned id, uint32_t now)
{
    struct exo_tm_sample s = exo_tm_latest(r, id);
    if (s.state != EXO_TM_UNOBSERVED && now - s.at_ms >= 3u * exo_tm_interval(id)) {
        s.state = EXO_TM_STALE;
        s.value = EXO_TM_NA;
    }
    return s;
}
static inline struct exo_tm_sample exo_tm_history(const struct exo_tm_registry *r, unsigned id, unsigned age)
{
    const struct exo_tm_sample absent = {0, EXO_TM_NA, EXO_TM_UNOBSERVED};
    if (!r || id >= EXO_TM_COUNT || age >= r->metric[id].count) return absent;
    const struct exo_tm_series *s = &r->metric[id];
    return s->sample[(s->next + EXO_TM_HISTORY - 1u - age) % EXO_TM_HISTORY];
}
#endif
