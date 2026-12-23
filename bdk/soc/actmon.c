/*
 * Activity Monitor driver for Tegra X1
 *
 * Copyright (c) 2021 CTCaer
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

#include "actmon.h"
#include "clock.h"
#include "t210.h"
#include "timer.h"

/* Global registers */
#define ACTMON_GLB_STATUS          0x0
#define  ACTMON_MCCPU_MON_ACT      BIT(8)
#define  ACTMON_MCALL_MON_ACT      BIT(9)
#define  ACTMON_CPU_FREQ_MON_ACT   BIT(10)
#define  ACTMON_APB_MON_ACT        BIT(12)
#define  ACTMON_AHB_MON_ACT        BIT(13)
#define  ACTMON_BPMP_MON_ACT       BIT(14)
#define  ACTMON_CPU_MON_ACT        BIT(15)
#define  ACTMON_MCCPU_INTR         BIT(25)
#define  ACTMON_MCALL_INTR         BIT(26)
#define  ACTMON_CPU_FREQ_INTR      BIT(27)
#define  ACTMON_APB_INTR           BIT(28)
#define  ACTMON_AHB_INTR           BIT(29)
#define  ACTMON_BPMP_INTR          BIT(30)
#define  ACTMON_CPU_INTR           BIT(31)
#define ACTMON_GLB_PERIOD_CTRL     0x4
#define  ACTMON_GLB_PERIOD_USEC    BIT(8)
#define  ACTMON_GLB_PERIOD_SAMPLE(n) (((n) - 1) & 0xFF)

/* Device Registers */
#define ACTMON_DEV_BASE            ACTMON_BASE + 0x80
#define  ACTMON_DEV_SIZE           0x40
/* CTRL */
#define  ACTMON_DEV_CTRL_K_VAL(k)                       (((k) & 7) << 10)
#define  ACTMON_DEV_CTRL_ENB_PERIODIC                   BIT(18)
#define  ACTMON_DEV_CTRL_AT_END_EN                      BIT(19)
#define  ACTMON_DEV_CTRL_AVG_BELOW_WMARK_EN             BIT(20)
#define  ACTMON_DEV_CTRL_AVG_ABOVE_WMARK_EN             BIT(21)
#define  ACTMON_DEV_CTRL_WHEN_OVERFLOW_EN               BIT(22)
#define  ACTMON_DEV_CTRL_CONSECUTIVE_BELOW_WMARK_NUM(n) (((n) & 7) << 23)
#define  ACTMON_DEV_CTRL_CONSECUTIVE_ABOVE_WMARK_NUM(n) (((n) & 7) << 26)
#define  ACTMON_DEV_CTRL_CONSECUTIVE_BELOW_WMARK_EN     BIT(29)
#define  ACTMON_DEV_CTRL_CONSECUTIVE_ABOVE_WMARK_EN     BIT(30)
#define  ACTMON_DEV_CTRL_ENB                            BIT(31)
/* INTR_STATUS */
#define  ACTMON_DEV_ISTS_AVG_ABOVE_WMARK   BIT(24)
#define  ACTMON_DEV_ISTS_AVG_BELOW_WMARK   BIT(25)
#define  ACTMON_DEV_ISTS_WHEN_OVERFLOW     BIT(26)
#define  ACTMON_DEV_ISTS_AT_END            BIT(29)
#define  ACTMON_DEV_ISTS_CONSECUTIVE_LOWER BIT(30)
#define  ACTMON_DEV_ISTS_CONSECUTIVE_UPPER BIT(31)

/* Histogram Registers */
#define ACTMON_HISTOGRAM_CONFIG    0x300
#define  ACTMON_HIST_CFG_ACTIVE                   BIT(0)
#define  ACTMON_HIST_CFG_LINEAR_MODE              BIT(1)
#define  ACTMON_HIST_CFG_NO_UNDERFLOW_BUCKET      BIT(2)
#define  ACTMON_HIST_CFG_STALL_ON_SINGLE_SATURATE BIT(3)
#define  ACTMON_HIST_CFG_SHIFT(s)                 (((s) & 0x1F) << 4)
#define  ACTMON_HIST_CFG_SOURCE(s)                (((s) & 0xF) << 12)
#define ACTMON_HISTOGRAM_CTRL      0x304
#define  ACTMON_HIST_CTRL_CLEAR_ALL               BIT(0)
#define ACTMON_HISTOGRAM_DATA_BASE 0x380
#define  ACTMON_HISTOGRAM_DATA_NUM 32

#define ACTMON_FREQ      19200000
#define ACTMON_PERIOD_MS 20
#define DEV_COUNT_WEIGHT 5

typedef struct _actmon_dev_reg_t
{
	vu32 ctrl;
	vu32 upper_wnark;
	vu32 lower_wmark;
	vu32 init_avg;
	vu32 avg_upper_wmark;
	vu32 avg_lower_wmark;
	vu32 count_weight;
	vu32 count;
	vu32 avg_count;
	vu32 intr_status;
	vu32 ctrl2;
	vu32 rsvd[5];
} actmon_dev_reg_t;

void actmon_hist_enable(actmon_hist_src_t src)
{
	ACTMON(ACTMON_HISTOGRAM_CONFIG) = ACTMON_HIST_CFG_SOURCE(src) | ACTMON_HIST_CFG_ACTIVE;
	ACTMON(ACTMON_HISTOGRAM_CTRL) = ACTMON_HIST_CTRL_CLEAR_ALL;
}

void actmon_hist_disable()
{
	ACTMON(ACTMON_HISTOGRAM_CONFIG) = 0;
}

void actmon_hist_get(u32 *histogram)
{
	if (histogram)
	{
		for (u32 i = 0; i < ACTMON_HISTOGRAM_DATA_NUM; i++)
			histogram[i] = ACTMON(ACTMON_HISTOGRAM_DATA_BASE + i * sizeof(u32));
	}
}

void actmon_dev_enable(actmon_dev_t dev)
{
	actmon_dev_reg_t *regs = (actmon_dev_reg_t *)(ACTMON_DEV_BASE + (dev * ACTMON_DEV_SIZE));

	regs->init_avg = ACTMON_FREQ * ACTMON_PERIOD_MS * DEV_COUNT_WEIGHT / 100;
	regs->count_weight = DEV_COUNT_WEIGHT;

	regs->ctrl = ACTMON_DEV_CTRL_ENB | ACTMON_DEV_CTRL_ENB_PERIODIC | ACTMON_DEV_CTRL_K_VAL(7); // 128 samples average.
}

void actmon_dev_disable(actmon_dev_t dev)
{
	actmon_dev_reg_t *regs = (actmon_dev_reg_t *)(ACTMON_DEV_BASE + (dev * ACTMON_DEV_SIZE));

	regs->ctrl = 0;
}

u32 actmon_dev_get_load(actmon_dev_t dev)
{
	actmon_dev_reg_t *regs = (actmon_dev_reg_t *)(ACTMON_DEV_BASE + (dev * ACTMON_DEV_SIZE));

	// Get load-based sampling. 1 decimal point precision.
	u32 load = regs->count * 100 / (ACTMON_FREQ / (ACTMON_PERIOD_MS * DEV_COUNT_WEIGHT));

	return load;
}

u32 actmon_dev_get_load_avg(actmon_dev_t dev)
{
	actmon_dev_reg_t *regs = (actmon_dev_reg_t *)(ACTMON_DEV_BASE + (dev * ACTMON_DEV_SIZE));

	// Get load-based sampling. 1 decimal point precision.
	u32 avg_load = regs->avg_count * 100 / (ACTMON_FREQ / (ACTMON_PERIOD_MS * DEV_COUNT_WEIGHT));

	return avg_load;
}

void atmon_dev_all_disable()
{
	// TODO: do a global reset?
}

static int actmon_diag_quarantined;
static int actmon_diag_running;

static int actmon_read_count(actmon_dev_t dev,u32 *count)
{
    if (actmon_diag_quarantined || !count || (dev != ACTMON_DEV_CPU && dev != ACTMON_DEV_MC_ALL && dev != ACTMON_DEV_BPMP))
        return 0;
    const u32 mask = BIT(CLK_V_ACTMON);
    /* CAR is accessible even if ACTMON is gated. Never touch a gated IP. */
    if (!(CLOCK(CLK_RST_CONTROLLER_CLK_OUT_ENB_V) & mask) ||
        (CLOCK(CLK_RST_CONTROLLER_RST_DEVICES_V) & mask))
        return 0;
    if (ACTMON(ACTMON_GLB_PERIOD_CTRL) != ACTMON_GLB_PERIOD_SAMPLE(ACTMON_PERIOD_MS))
        return 0;
    actmon_dev_reg_t *regs = (actmon_dev_reg_t *)(ACTMON_DEV_BASE + (dev * ACTMON_DEV_SIZE));
    const u32 needed = ACTMON_DEV_CTRL_ENB | ACTMON_DEV_CTRL_ENB_PERIODIC;
    if ((regs->ctrl & needed) != needed || regs->count_weight != DEV_COUNT_WEIGHT ||
        (regs->intr_status & ACTMON_DEV_ISTS_WHEN_OVERFLOW))
        return 0;
    u32 value = regs->count;
    if (value > 0x7fffffffu || (regs->intr_status & ACTMON_DEV_ISTS_WHEN_OVERFLOW))
        return 0;
    *count = value;
    return 1;
}

int actmon_read_existing_count(actmon_dev_t dev,u32 *count)
{
    /* No incomplete diagnostic window is visible to passive consumers. */
    return !actmon_diag_running && actmon_read_count(dev,count);
}

#define ACTMON_DIAG_DWELL_US 40000u
#define ACTMON_DIAG_DEADLINE_US 60000u
#define ACTMON_DIAG_SOURCE ((6u << 29) | CLK_SRC_DIV(1))
static u32 actmon_diag_source, actmon_diag_started;

static int actmon_diag_idle(void)
{
    const u32 mask = BIT(CLK_V_ACTMON);
    return !(CLOCK(CLK_RST_CONTROLLER_CLK_OUT_ENB_V) & mask) &&
            (CLOCK(CLK_RST_CONTROLLER_RST_DEVICES_V) & mask);
}

static int actmon_diag_live(void)
{
    const u32 mask = BIT(CLK_V_ACTMON);
    return (CLOCK(CLK_RST_CONTROLLER_CLK_OUT_ENB_V) & mask) &&
           !(CLOCK(CLK_RST_CONTROLLER_RST_DEVICES_V) & mask);
}

static int actmon_diag_restore(int result)
{
    clock_disable_actmon();
    if (actmon_diag_idle()) {
        CLOCK(CLK_RST_CONTROLLER_CLK_SOURCE_ACTMON) = actmon_diag_source;
        (void)CLOCK(CLK_RST_CONTROLLER_CLK_SOURCE_ACTMON);
    }
    if (!actmon_diag_idle() || CLOCK(CLK_RST_CONTROLLER_CLK_SOURCE_ACTMON) != actmon_diag_source) {
        actmon_diag_quarantined = 1;
        result = ACTMON_DIAG_RESTORE_FAILED;
    }
    actmon_diag_running = 0;
    return result;
}

/* If an unrelated owner changed the clock during our cooperative lease,
 * do not reset or reconfigure that block. Quarantine rather than guess. */
static int actmon_diag_lost(void)
{
    actmon_diag_running = 0;
    actmon_diag_quarantined = 1;
    return ACTMON_DIAG_RESTORE_FAILED;
}

static int actmon_diag_intact(void)
{
    return actmon_diag_live() &&
           CLOCK(CLK_RST_CONTROLLER_CLK_SOURCE_ACTMON) == ACTMON_DIAG_SOURCE;
}

int actmon_diag_begin(void)
{
    if (actmon_diag_quarantined) return ACTMON_DIAG_RESTORE_FAILED;
    if (actmon_diag_running || !actmon_diag_idle()) return ACTMON_DIAG_BUSY;
    actmon_diag_running = 1;
    actmon_diag_source = CLOCK(CLK_RST_CONTROLLER_CLK_SOURCE_ACTMON);
    clock_enable_actmon();
    if (!actmon_diag_intact()) return actmon_diag_restore(ACTMON_DIAG_INVALID);

    ACTMON(ACTMON_GLB_PERIOD_CTRL) = ACTMON_GLB_PERIOD_SAMPLE(ACTMON_PERIOD_MS);
    actmon_dev_enable(ACTMON_DEV_CPU);
    actmon_dev_enable(ACTMON_DEV_BPMP);
    actmon_dev_enable(ACTMON_DEV_MC_ALL);
    (void)ACTMON(ACTMON_GLB_PERIOD_CTRL);
    actmon_diag_started = get_tmr_us();
    return ACTMON_DIAG_PENDING;
}

int actmon_diag_poll(actmon_diag_sample_t *out)
{
    if (!out) return ACTMON_DIAG_INVALID;
    *out = (actmon_diag_sample_t){0};
    if (actmon_diag_quarantined) return ACTMON_DIAG_RESTORE_FAILED;
    if (!actmon_diag_running) return ACTMON_DIAG_INVALID;
    if (!actmon_diag_intact()) return actmon_diag_lost();

    u32 elapsed = get_tmr_us() - actmon_diag_started;
    if (elapsed < ACTMON_DIAG_DWELL_US) return ACTMON_DIAG_PENDING;
    if (elapsed > ACTMON_DIAG_DEADLINE_US)
        return actmon_diag_restore(ACTMON_DIAG_INVALID);

    actmon_diag_sample_t sample = {0};
    if (actmon_read_count(ACTMON_DEV_CPU,&sample.cpu))
        sample.valid_mask |= ACTMON_DIAG_CPU;
    if (actmon_read_count(ACTMON_DEV_BPMP,&sample.bpmp))
        sample.valid_mask |= ACTMON_DIAG_BPMP;
    if (actmon_read_count(ACTMON_DEV_MC_ALL,&sample.mc))
        sample.valid_mask |= ACTMON_DIAG_MC;
    int result = actmon_diag_restore(sample.valid_mask ? ACTMON_DIAG_OK : ACTMON_DIAG_INVALID);
    if (result == ACTMON_DIAG_OK) *out = sample;
    return result;
}

int actmon_diag_cancel(void)
{
    if (actmon_diag_quarantined) return ACTMON_DIAG_RESTORE_FAILED;
    if (!actmon_diag_running) return ACTMON_DIAG_OK;
    if (!actmon_diag_intact()) return actmon_diag_lost();
    return actmon_diag_restore(ACTMON_DIAG_OK);
}

/* Compatibility wrapper for standalone diagnostics, not UI scheduling. */
int actmon_diag_capture(actmon_diag_sample_t *out)
{
    if (!out) return ACTMON_DIAG_INVALID;
    *out = (actmon_diag_sample_t){0};
    int result = actmon_diag_begin();
    if (result != ACTMON_DIAG_PENDING) return result;
    usleep(ACTMON_DIAG_DWELL_US);
    result = actmon_diag_poll(out);
    if (result == ACTMON_DIAG_PENDING) {
        int cleanup = actmon_diag_cancel();
        return cleanup == ACTMON_DIAG_OK ? ACTMON_DIAG_INVALID : cleanup;
    }
    return result;
}

void actmon_init()
{
	clock_enable_actmon();

	// Set period.
	ACTMON(ACTMON_GLB_PERIOD_CTRL) = ACTMON_GLB_PERIOD_SAMPLE(ACTMON_PERIOD_MS);
}

void actmon_end()
{
	clock_disable_actmon();
}