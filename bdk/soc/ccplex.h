/*
 * Copyright (c) 2018 naehrwert
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms and conditions of the GNU General Public License,
 * version 2, as published by the Free Software Foundation.
 *
 * This program is distributed in the hope it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#ifndef _CCPLEX_H_
#define _CCPLEX_H_

#include <utils/types.h>

void ccplex_boot_cpu0(u32 entry, bool lock);
void ccplex_powergate_cpu0();

#if defined(EXO_CCPLEX_CHECKED_POWER)
#include "../../exoboot/core/p0_ccplex_checked.h"

/* Lab-only one-shot owner. The checked path never locks the reset vector.
 * REFUSED before mutation may retry. FAILED/OK-stop are terminal for this
 * boot; UNCERTAIN quarantines the adapter. */
enum exo_p0_ccplex_result ccplex_boot_cpu0_checked(
	u32 entry, struct exo_p0_ccplex_report *report);
enum exo_p0_ccplex_result ccplex_powergate_cpu0_checked(
	struct exo_p0_ccplex_report *report);
#endif

#endif
