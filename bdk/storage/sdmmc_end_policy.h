/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_SDMMC_END_POLICY_H
#define EXOBOOT_SDMMC_END_POLICY_H

struct sdmmc_end_ops
{
	int (*quiesced)(void *context);
	int (*management_allowed)(void *context);
	int (*go_idle)(void *context);
	void (*controller_end)(void *context);
	void (*retire_software_state)(void *context);
};

/* Shared production policy for safely retiring an SDMMC storage context.
 * Predicates are exact-positive: uncertain state fails closed. */
static inline int sdmmc_end_policy(const struct sdmmc_end_ops *ops,
	void *context)
{
	if (!ops || !ops->quiesced || !ops->management_allowed ||
		!ops->go_idle || !ops->controller_end ||
		!ops->retire_software_state)
		return 1;

	if (ops->quiesced(context) == 1)
		return 0;

	if (ops->management_allowed(context) != 1)
		return 1;

	if (ops->go_idle(context) != 0)
		return 1;

	ops->controller_end(context);
	ops->retire_software_state(context);

	return ops->quiesced(context) == 1 ? 0 : 1;
}

#endif
