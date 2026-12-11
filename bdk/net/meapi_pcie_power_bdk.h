/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_MEAPI_PCIE_POWER_BDK_H
#define EXO_MEAPI_PCIE_POWER_BDK_H
#include "meapi_pcie_power.h"

enum pr_power_reg { PR_POWER_REG_CLAMP, PR_POWER_REG_PLLE_BASE,
    PR_POWER_REG_PLLE_MISC, PR_POWER_REG_PLLE_AUX, PR_POWER_REG_COUNT };
struct pr_power_evidence {
    uint32_t chip,flags,clamp_raw,plle_base,plle_misc,plle_aux;
    unsigned clamp_bit,plle_enabled,plle_locked,plle_sequence;
    unsigned decoded;
};
typedef int (*pr_power_read_fn)(void *,enum pr_power_reg,uint32_t *);
int pr_power_capture_evidence(int (*snapshot)(void *,struct pr_snapshot *),
    pr_power_read_fn read,void *ctx,struct pr_power_evidence *out);
int pr_bdk_power_evidence(struct pr_power_evidence *out);

/* Exact private-domain action mapping, no shared register operations. */
enum pr_power_primitive { PR_PRIMITIVE_GATE, PR_PRIMITIVE_CLOCK_SET,
    PR_PRIMITIVE_CLOCK_CLEAR };
struct pr_power_command { enum pr_power_primitive primitive; uint32_t value; };
int pr_power_plan(const struct pr_snapshot *snapshot,enum pr_power_action action,
    struct pr_power_command *out);
/* Physical provider deliberately disabled pending board qualification. */
const struct pr_power_ops *pr_bdk_power_ops(void);
#endif
