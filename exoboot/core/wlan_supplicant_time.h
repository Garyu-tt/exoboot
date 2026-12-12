/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_WLAN_SUPPLICANT_TIME_H
#define EXO_WLAN_SUPPLICANT_TIME_H
#include <stdint.h>
/* Serialized owner only. No autonomous threads or hardware reads.
 * Poll must be called with continuity evidence from the supervisor.
 * A negative result requires stopping the owning WPA session. */
int wso_begin(void);
int wso_end(void);
int wso_advance(uint64_t now,unsigned budget);
int wso_poll_counter(uint32_t raw,int continuous,unsigned budget);
int wso_next_due(uint64_t *due);
int wso_faulted(void);
int wso_active(void);
/* A trusted UTC sample, anchored to the active monotonic scope. */
int wso_wall_set(uint64_t sec,unsigned usec);
int wso_dispatch(unsigned budget);
#endif
