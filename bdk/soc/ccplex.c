/*
 * Copyright (c) 2018 naehrwert
 * Copyright (c) 2018-2024 CTCaer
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

#include <memory_map.h>
#include <soc/ccplex.h>
#include <soc/hw_init.h>
#include <soc/i2c.h>
#include <soc/clock.h>
#include <soc/pmc.h>
#include <soc/t210.h>
#include <power/max77620.h>
#include <power/max7762x.h>
#include <power/max77812.h>
#include <utils/util.h>

#define CCPLEX_FLOWCTRL_POWERGATING 0

static void _ccplex_enable_power_t210()
{
	// Configure GPIO5 and enable output in order to power CPU pmic.
	max77620_config_gpio(5, MAX77620_GPIO_OUTPUT_ENABLE);

	// Configure CPU pmic.
	// 1-3.x: MAX77621_NFSR_ENABLE.
	// 1.0.0-3.x: MAX77621_T_JUNCTION_120 | MAX77621_CKKADV_TRIP_DISABLE | MAX77621_INDUCTOR_NOMINAL.
	max77621_config_default(REGULATOR_CPU0, MAX77621_CTRL_HOS_CFG);

	// Set voltage and enable cluster power.
	max7762x_regulator_set_voltage(REGULATOR_CPU0, 950000);
	max7762x_regulator_enable(REGULATOR_CPU0, true);
}

static void _ccplex_enable_power_t210b01()
{
	// Set voltage and enable cluster power.
	max7762x_regulator_set_voltage(REGULATOR_CPU1, 800000);
	max7762x_regulator_enable(REGULATOR_CPU1, true);
}

static void _ccplex_disable_power()
{
	// Disable cluster power.
	if (hw_get_chip_id() == GP_HIDREV_MAJOR_T210)
	{
		max7762x_regulator_enable(REGULATOR_CPU0, false);
		i2c_send_byte(I2C_5, MAX77620_I2C_ADDR, MAX77620_REG_GPIO5, 0);
	}
	else
		max7762x_regulator_enable(REGULATOR_CPU1, false);
}

void ccplex_boot_cpu0(u32 entry, bool lock)
{
	// Set ACTIVE_CLUSER to FAST.
	FLOW_CTLR(FLOW_CTLR_BPMP_CLUSTER_CONTROL) &= ~CLUSTER_CTRL_ACTIVE_SLOW;

	if (hw_get_chip_id() == GP_HIDREV_MAJOR_T210)
		_ccplex_enable_power_t210();
	else
		_ccplex_enable_power_t210b01();

	clock_enable_pllx();

	// Configure MSELECT source and enable clock to 102MHz.
	CLOCK(CLK_RST_CONTROLLER_CLK_SOURCE_MSELECT) = (0 << 29) | CLK_SRC_DIV(4);
	CLOCK(CLK_RST_CONTROLLER_CLK_ENB_V_SET)      = BIT(CLK_V_MSELECT);

	// Configure initial CPU clock frequency and enable clock.
	CLOCK(CLK_RST_CONTROLLER_CCLK_BURST_POLICY)  = 0x20008888; // PLLX_OUT0_LJ.
	CLOCK(CLK_RST_CONTROLLER_SUPER_CCLK_DIVIDER) = BIT(31);    // SUPER_CDIV_ENB.
	CLOCK(CLK_RST_CONTROLLER_CLK_ENB_V_SET)      = BIT(CLK_V_CPUG);

	clock_enable_coresight();

	// CAR2PMC_CPU_ACK_WIDTH should be set to 0.
	CLOCK(CLK_RST_CONTROLLER_CPU_SOFTRST_CTRL2) &= 0xFFFFF000;

	// Enable CPU main rail.
	pmc_domain_pwrgate_set(POWER_RAIL_CRAIL, ENABLE);
	// Enable cluster 0 non-CPU rail.
	pmc_domain_pwrgate_set(POWER_RAIL_C0NC,  ENABLE);
	// Enable CPU0 rail.
	pmc_domain_pwrgate_set(POWER_RAIL_CE0,   ENABLE);

	// Request and wait for RAM repair. Needed for the Fast cluster.
	FLOW_CTLR(FLOW_CTLR_RAM_REPAIR) = RAM_REPAIR_REQ;
	while (!(FLOW_CTLR(FLOW_CTLR_RAM_REPAIR) & RAM_REPAIR_STS))
		;

	EXCP_VEC(EVP_CPU_RESET_VECTOR) = 0;

	// Set reset vector.
	SB(SB_AA64_RESET_LOW)  = entry | SB_AA64_RST_AARCH64_MODE_EN;
	SB(SB_AA64_RESET_HIGH) = 0;

	// Non-secure reset vector write disable.
	if (lock)
	{
		SB(SB_CSR) = SB_CSR_NS_RST_VEC_WR_DIS;
		(void)SB(SB_CSR);
	}

	// Tighten up the security aperture.
	// MC(MC_TZ_SECURITY_CTRL) = TZ_SEC_CTRL_CPU_STRICT_TZ_APERTURE_CHECK;

	// Clear MSELECT reset.
	CLOCK(CLK_RST_CONTROLLER_RST_DEV_V_CLR)      = BIT(CLK_V_MSELECT);
	// Clear NONCPU reset.
	CLOCK(CLK_RST_CONTROLLER_RST_CPUG_CMPLX_CLR) = BIT(29); // CLR_NONCPURESET.
	// Clear CPU0 reset.
	// < 5.x: 0x411F000F, Clear CPU{0,1,2,3} POR and CORE, CX0, L2, and DBG reset.
	CLOCK(CLK_RST_CONTROLLER_RST_CPUG_CMPLX_CLR) = BIT(30) | BIT(24) | BIT(16) | BIT(0);
}

void ccplex_powergate_cpu0()
{
#if CCPLEX_FLOWCTRL_POWERGATING
	// Halt CPU0.
	FLOW_CTLR(FLOW_CTLR_HALT_CPU0_EVENTS) = HALT_MODE_STOP_UNTIL_IRQ;

	// Powergate cluster via flow control without waiting for WFI.
	FLOW_CTLR(FLOW_CTLR_CPU0_CSR) = CSR_INTR_FLAG | CSR_EVENT_FLAG | CSR_ENABLE_EXT_CPU_RAIL | CSR_WAIT_WFI_NONE | CSR_ENABLE;

	// Wait for the rail power off to finish.
	while((FLOW_CTLR(FLOW_CTLR_CPU_PWR_CSR) & CPU_PWR_RAIL_STS_MASK) != CPU_PWR_RAIL_OFF);

	// Set CPU0 to waitevent.
	FLOW_CTLR(FLOW_CTLR_HALT_CPU0_EVENTS) = HALT_MODE_WAITEVENT;
#endif

	// Set CPU0 POR and CORE, CX0, L2, and DBG reset.
	CLOCK(CLK_RST_CONTROLLER_RST_CPUG_CMPLX_SET) = BIT(30) | BIT(24) | BIT(16) | BIT(0);
	// Set NONCPU reset.
	CLOCK(CLK_RST_CONTROLLER_RST_CPUG_CMPLX_SET) = BIT(29);

	// Disable CE0.
	pmc_domain_pwrgate_set(POWER_RAIL_CE0,   DISABLE);
	// Disable cluster 0 non-CPU.
	pmc_domain_pwrgate_set(POWER_RAIL_C0NC,  DISABLE);
	// Disable CPU rail.
	pmc_domain_pwrgate_set(POWER_RAIL_CRAIL, DISABLE);

	clock_disable_coresight();

	// Clear out MSELECT and CPU clocks.
	CLOCK(CLK_RST_CONTROLLER_CLK_ENB_V_CLR) = BIT(CLK_V_CPUG);

	_ccplex_disable_power();
}

#if defined(EXO_CCPLEX_CHECKED_POWER)
#include <power/max7762x_p0_observe.h>
#include <soc/ccplex_p0_observe.h>

#define CCPLEX_CHECKED_RAILS (BIT(POWER_RAIL_CRAIL) | BIT(POWER_RAIL_C0NC) | BIT(POWER_RAIL_CE0))
#define CCPLEX_CHECKED_CPU0_RESETS (BIT(30) | BIT(24) | BIT(16) | BIT(0))
#define CCPLEX_CHECKED_ALL_RESETS (CCPLEX_CHECKED_CPU0_RESETS | BIT(29))
#define CCPLEX_CHECKED_CPU0_CLOCK_STOP BIT(8)
#define CCPLEX_CHECKED_REPAIR_BUDGET_US 10000
#define CCPLEX_CHECKED_REPAIR_POLLS 100000
#define CCPLEX_CHECKED_GPIO5_BUDGET_US 2000
#define CCPLEX_CHECKED_GPIO5_POLLS 32

enum ccplex_checked_owner {
	CCPLEX_CHECKED_IDLE,
	CCPLEX_CHECKED_RUNNING,
	CCPLEX_CHECKED_COMPLETE,
	CCPLEX_CHECKED_QUARANTINED
};

struct ccplex_checked_context {
	u32 chip;
	u32 cluster_control;
	int cluster_captured;
};

static enum ccplex_checked_owner _ccplex_checked_owner;
static struct ccplex_checked_context _ccplex_checked_context;

static int _ccplex_checked_read(u32 value)
{
	return value != UINT32_MAX;
}

static int _ccplex_checked_select_fast(struct ccplex_checked_context *context)
{
	if (!context->cluster_captured)
		return 0;
	u32 expected = context->cluster_control & ~CLUSTER_CTRL_ACTIVE_SLOW;
	FLOW_CTLR(FLOW_CTLR_BPMP_CLUSTER_CONTROL) = expected;
	u32 cluster = FLOW_CTLR(FLOW_CTLR_BPMP_CLUSTER_CONTROL);
	return _ccplex_checked_read(cluster) && cluster == expected;
}

static int _ccplex_checked_reset_state(int asserted)
{
	u32 value = CLOCK(CLK_RST_CONTROLLER_RST_CPU_CMPLX_SET);
	if (!_ccplex_checked_read(value))
		return 0;
	return asserted ?
		(value & CCPLEX_CHECKED_ALL_RESETS) == CCPLEX_CHECKED_ALL_RESETS :
		(value & CCPLEX_CHECKED_ALL_RESETS) == 0;
}

static int _ccplex_checked_rail_state(enum exo_p0_ccplex_rail selected, int enabled)
{
	static const pmc_power_rail_t rails[] = {
		POWER_RAIL_CRAIL, POWER_RAIL_C0NC, POWER_RAIL_CE0
	};
	if ((unsigned)selected >= ARRAY_SIZE(rails))
		return 0;
	u32 value = PMC(APBDEV_PMC_PWRGATE_STATUS);
	if (!_ccplex_checked_read(value))
		return 0;
	u32 bit = BIT(rails[selected]);
	return enabled ? (value & bit) == bit : (value & bit) == 0;
}

static int _ccplex_checked_pmic_field(u32 chip, int enabled)
{
	struct exo_p0_pmic_field field;
	if (!max7762x_p0_cpu_enable_field(chip, &field))
		return 0;
	u8 value = 0;
	if (i2c_recv_buf_small(&value, 1, field.bus, field.address, field.reg))
		return 0;
	u8 mode = value & field.mask;
	return enabled ? mode == field.enabled : mode == 0;
}

static int _ccplex_checked_cpu_voltage(u32 chip)
{
	struct exo_p0_pmic_field field;
	if (!max7762x_p0_cpu_enable_field(chip, &field))
		return 0;
	u8 value = 0;
	u32 reg = chip == GP_HIDREV_MAJOR_T210 ?
		MAX77621_REG_VOUT : MAX77812_REG_M4_VOUT;
	u8 mask = chip == GP_HIDREV_MAJOR_T210 ?
		MAX77621_DVC_DVS_VOLT_MASK : MAX77812_BUCK_VOLT_MASK;
	/* These are the exact multipliers produced by the existing regulator
	 * tables for 950 mV (Erista) and 800 mV (Mariko). */
	u8 expected = chip == GP_HIDREV_MAJOR_T210 ? 55 : 110;
	return !i2c_recv_buf_small(&value, 1, field.bus, field.address, reg) &&
		(value & mask) == expected;
}

struct ccplex_checked_gpio5_context {
	enum exo_p0_ccplex_gpio5_expect expected;
};

static uint32_t _ccplex_checked_gpio5_clock(void *opaque)
{
	(void)opaque;
	return get_tmr_us();
}

static enum exo_p0_sample _ccplex_checked_gpio5_sample(void *opaque)
{
	struct ccplex_checked_gpio5_context *context = opaque;
	u8 alternate = 0, gpio = 0;
	if (i2c_recv_buf_small(&alternate, 1, I2C_5, MAX77620_I2C_ADDR,
		MAX77620_REG_AME_GPIO) ||
		i2c_recv_buf_small(&gpio, 1, I2C_5, MAX77620_I2C_ADDR,
		MAX77620_REG_GPIO5))
		return EXO_P0_SAMPLE_UNREADABLE;
	return exo_p0_ccplex_gpio5_readback(alternate, gpio, context->expected) ?
		EXO_P0_SAMPLE_READY : EXO_P0_SAMPLE_BUSY;
}

static int _ccplex_checked_gpio5(enum exo_p0_ccplex_gpio5_expect expected)
{
	struct ccplex_checked_gpio5_context context = { .expected = expected };
	if (expected != EXO_P0_CCPLEX_GPIO5_OUTPUT_HIGH)
		return _ccplex_checked_gpio5_sample(&context) == EXO_P0_SAMPLE_READY;
	return exo_p0_wait_bounded(_ccplex_checked_gpio5_clock,
		_ccplex_checked_gpio5_sample, &context,
		CCPLEX_CHECKED_GPIO5_BUDGET_US, CCPLEX_CHECKED_GPIO5_POLLS) ==
		EXO_P0_WAIT_READY;
}

static int _ccplex_checked_max77621_defaults(void)
{
	u8 control1 = 0, control2 = 0;
	return !i2c_recv_buf_small(&control1, 1, I2C_5, MAX77621_CPU_I2C_ADDR,
		MAX77621_REG_CONTROL1) &&
		!i2c_recv_buf_small(&control2, 1, I2C_5, MAX77621_CPU_I2C_ADDR,
		MAX77621_REG_CONTROL2) &&
		control1 == MAX77621_CPU_CTRL1_HOS_DEFAULT &&
		control2 == MAX77621_CPU_CTRL2_HOS_DEFAULT;
}

static int _ccplex_checked_pmic(void *opaque, int enable)
{
	struct ccplex_checked_context *context = opaque;
	u32 regulator = context->chip == GP_HIDREV_MAJOR_T210 ?
		REGULATOR_CPU0 : REGULATOR_CPU1;
	if (enable)
	{
		if (context->chip == GP_HIDREV_MAJOR_T210)
		{
			max77620_config_gpio(5, MAX77620_GPIO_OUTPUT_ENABLE);
			if (!_ccplex_checked_gpio5(EXO_P0_CCPLEX_GPIO5_OUTPUT_HIGH))
				return 0;
			max77621_config_default(REGULATOR_CPU0, MAX77621_CTRL_HOS_CFG);
			if (!_ccplex_checked_max77621_defaults())
				return 0;
		}
		u32 voltage = context->chip == GP_HIDREV_MAJOR_T210 ? 950000 : 800000;
		if (max7762x_regulator_set_voltage(regulator, voltage))
			return 0;
		if (!_ccplex_checked_cpu_voltage(context->chip))
			return 0;
		if (max7762x_regulator_enable(regulator, true))
			return 0;
		return _ccplex_checked_pmic_field(context->chip, 1);
	}

	int result = 1;
	if (max7762x_regulator_enable(regulator, false))
		result = 0;
	if (context->chip == GP_HIDREV_MAJOR_T210)
	{
		if (i2c_send_byte(I2C_5, MAX77620_I2C_ADDR, MAX77620_REG_GPIO5, 0))
			result = 0;
		if (!_ccplex_checked_gpio5(EXO_P0_CCPLEX_GPIO5_OUTPUT_LOW))
			result = 0;
	}
	if (!_ccplex_checked_pmic_field(context->chip, 0))
		result = 0;
	return result;
}

static int _ccplex_checked_clocks(void *opaque, int enable)
{
	struct ccplex_checked_context *context = opaque;
	if (!enable)
	{
		int result = context->cluster_captured;
		CLOCK(CLK_RST_CONTROLLER_CLK_CPUG_CMPLX_SET) = CCPLEX_CHECKED_CPU0_CLOCK_STOP;
		u32 stopped = CLOCK(CLK_RST_CONTROLLER_CLK_CPUG_CMPLX);
		clock_disable_coresight();
		CLOCK(CLK_RST_CONTROLLER_CLK_ENB_V_CLR) = BIT(CLK_V_CPUG);
		u32 clocks = CLOCK(CLK_RST_CONTROLLER_CLK_OUT_ENB_V);
		if (context->cluster_captured)
		{
			FLOW_CTLR(FLOW_CTLR_BPMP_CLUSTER_CONTROL) = context->cluster_control;
			if (FLOW_CTLR(FLOW_CTLR_BPMP_CLUSTER_CONTROL) != context->cluster_control)
				result = 0;
		}
		return result && _ccplex_checked_read(stopped) && _ccplex_checked_read(clocks) &&
			(stopped & CCPLEX_CHECKED_CPU0_CLOCK_STOP) && !(clocks & BIT(CLK_V_CPUG));
	}

	if (!_ccplex_checked_select_fast(context) || !_ccplex_checked_reset_state(1))
		return 0;
	clock_enable_pllx();
	CLOCK(CLK_RST_CONTROLLER_CLK_SOURCE_MSELECT) = CLK_SRC_DIV(4);
	CLOCK(CLK_RST_CONTROLLER_CLK_ENB_V_SET) = BIT(CLK_V_MSELECT);
	CLOCK(CLK_RST_CONTROLLER_CCLK_BURST_POLICY) = 0x20008888;
	CLOCK(CLK_RST_CONTROLLER_SUPER_CCLK_DIVIDER) = BIT(31);
	CLOCK(CLK_RST_CONTROLLER_CLK_ENB_V_SET) = BIT(CLK_V_CPUG);
	CLOCK(CLK_RST_CONTROLLER_CLK_CPUG_CMPLX_CLR) = CCPLEX_CHECKED_CPU0_CLOCK_STOP;
	clock_enable_coresight();
	CLOCK(CLK_RST_CONTROLLER_CPU_SOFTRST_CTRL2) &= 0xFFFFF000;

	u32 pll = CLOCK(CLK_RST_CONTROLLER_PLLX_BASE);
	u32 source = CLOCK(CLK_RST_CONTROLLER_CLK_SOURCE_MSELECT);
	u32 policy = CLOCK(CLK_RST_CONTROLLER_CCLK_BURST_POLICY);
	u32 divider = CLOCK(CLK_RST_CONTROLLER_SUPER_CCLK_DIVIDER);
	u32 clocks = CLOCK(CLK_RST_CONTROLLER_CLK_OUT_ENB_V);
	u32 stopped = CLOCK(CLK_RST_CONTROLLER_CLK_CPUG_CMPLX);
	return _ccplex_checked_read(pll) && _ccplex_checked_read(source) &&
		_ccplex_checked_read(policy) && _ccplex_checked_read(divider) &&
		_ccplex_checked_read(clocks) && _ccplex_checked_read(stopped) &&
		(pll & (PLL_BASE_ENABLE | PLL_BASE_LOCK)) == (PLL_BASE_ENABLE | PLL_BASE_LOCK) &&
		source == CLK_SRC_DIV(4) && policy == 0x20008888 && (divider & BIT(31)) &&
		(clocks & (BIT(CLK_V_MSELECT) | BIT(CLK_V_CPUG))) ==
			(BIT(CLK_V_MSELECT) | BIT(CLK_V_CPUG)) &&
		!(stopped & CCPLEX_CHECKED_CPU0_CLOCK_STOP);
}

static int _ccplex_checked_rail(void *opaque, enum exo_p0_ccplex_rail selected,
	int enable)
{
	(void)opaque;
	static const pmc_power_rail_t rails[] = {
		POWER_RAIL_CRAIL, POWER_RAIL_C0NC, POWER_RAIL_CE0
	};
	if ((unsigned)selected >= ARRAY_SIZE(rails))
		return 0;
	int request = pmc_domain_pwrgate_set(rails[selected], enable ? ENABLE : DISABLE);
	return !request && _ccplex_checked_rail_state(selected, enable);
}

static int _ccplex_checked_power_readback(void *opaque, int enabled)
{
	(void)opaque;
	u32 rails = PMC(APBDEV_PMC_PWRGATE_STATUS);
	if (!_ccplex_checked_read(rails))
		return 0;
	if (!enabled)
		return !(rails & CCPLEX_CHECKED_RAILS) && _ccplex_checked_reset_state(1);
	u32 pll = CLOCK(CLK_RST_CONTROLLER_PLLX_BASE);
	u32 clocks = CLOCK(CLK_RST_CONTROLLER_CLK_OUT_ENB_V);
	return _ccplex_checked_read(pll) && _ccplex_checked_read(clocks) &&
		(rails & CCPLEX_CHECKED_RAILS) == CCPLEX_CHECKED_RAILS &&
		(pll & (PLL_BASE_ENABLE | PLL_BASE_LOCK)) == (PLL_BASE_ENABLE | PLL_BASE_LOCK) &&
		(clocks & (BIT(CLK_V_MSELECT) | BIT(CLK_V_CPUG))) ==
			(BIT(CLK_V_MSELECT) | BIT(CLK_V_CPUG)) &&
		_ccplex_checked_reset_state(1);
}

static uint32_t _ccplex_checked_repair_read(void *opaque)
{
	(void)opaque;
	return FLOW_CTLR(FLOW_CTLR_RAM_REPAIR);
}

static void _ccplex_checked_repair_write(void *opaque, uint32_t value)
{
	(void)opaque;
	FLOW_CTLR(FLOW_CTLR_RAM_REPAIR) = value;
}

static int _ccplex_checked_repair_request(void *opaque)
{
	return exo_p0_ccplex_issue_repair_request(_ccplex_checked_repair_read,
		_ccplex_checked_repair_write, opaque, RAM_REPAIR_REQ);
}

static enum exo_p0_wait_result _ccplex_checked_repair_wait(void *opaque)
{
	(void)opaque;
	return ccplex_p0_wait_ram_repair(CCPLEX_CHECKED_REPAIR_BUDGET_US,
		CCPLEX_CHECKED_REPAIR_POLLS);
}

static int _ccplex_checked_vector_write(void *opaque, uint32_t entry)
{
	(void)opaque;
	EXCP_VEC(EVP_CPU_RESET_VECTOR) = 0;
	SB(SB_AA64_RESET_LOW) = entry | SB_AA64_RST_AARCH64_MODE_EN;
	SB(SB_AA64_RESET_HIGH) = 0;
	return 1;
}

static int _ccplex_checked_vector_readback(void *opaque, uint32_t entry)
{
	(void)opaque;
	u32 legacy = EXCP_VEC(EVP_CPU_RESET_VECTOR);
	u32 low = SB(SB_AA64_RESET_LOW);
	u32 high = SB(SB_AA64_RESET_HIGH);
	u32 csr = SB(SB_CSR);
	return _ccplex_checked_read(legacy) && _ccplex_checked_read(low) &&
		_ccplex_checked_read(high) && _ccplex_checked_read(csr) && !legacy &&
		low == (entry | SB_AA64_RST_AARCH64_MODE_EN) && !high &&
		!(csr & SB_CSR_NS_RST_VEC_WR_DIS);
}

static int _ccplex_checked_resets(void *opaque, int release)
{
	struct ccplex_checked_context *context = opaque;
	if (!release)
	{
		/* RST_CPU_CMPLX_SET is the active-cluster readback. Select FAST
		 * before asserting the explicit G-cluster reset strobes so the
		 * following read verifies the same cluster. */
		int result = _ccplex_checked_select_fast(context);
		CLOCK(CLK_RST_CONTROLLER_RST_CPUG_CMPLX_SET) = CCPLEX_CHECKED_CPU0_RESETS;
		CLOCK(CLK_RST_CONTROLLER_RST_CPUG_CMPLX_SET) = BIT(29);
		return result && _ccplex_checked_reset_state(1);
	}
	if (!_ccplex_checked_reset_state(1))
		return 0;
	CLOCK(CLK_RST_CONTROLLER_RST_DEV_V_CLR) = BIT(CLK_V_MSELECT);
	u32 devices = CLOCK(CLK_RST_CONTROLLER_RST_DEVICES_V);
	if (!_ccplex_checked_read(devices) || (devices & BIT(CLK_V_MSELECT)))
		return 0;
	CLOCK(CLK_RST_CONTROLLER_RST_CPUG_CMPLX_CLR) = BIT(29);
	CLOCK(CLK_RST_CONTROLLER_RST_CPUG_CMPLX_CLR) = CCPLEX_CHECKED_CPU0_RESETS;
	return 1;
}

static int _ccplex_checked_running(void *opaque, uint32_t entry)
{
	(void)opaque;
	u32 rails = PMC(APBDEV_PMC_PWRGATE_STATUS);
	u32 clocks = CLOCK(CLK_RST_CONTROLLER_CLK_OUT_ENB_V);
	u32 stopped = CLOCK(CLK_RST_CONTROLLER_CLK_CPUG_CMPLX);
	return _ccplex_checked_read(rails) && _ccplex_checked_read(clocks) &&
		_ccplex_checked_read(stopped) &&
		(rails & CCPLEX_CHECKED_RAILS) == CCPLEX_CHECKED_RAILS &&
		(clocks & BIT(CLK_V_CPUG)) && !(stopped & CCPLEX_CHECKED_CPU0_CLOCK_STOP) &&
		_ccplex_checked_reset_state(0) &&
		_ccplex_checked_vector_readback(opaque, entry);
}

static int _ccplex_checked_stopped(void *opaque)
{
	struct ccplex_checked_context *context = opaque;
	u32 rails = PMC(APBDEV_PMC_PWRGATE_STATUS);
	u32 clocks = CLOCK(CLK_RST_CONTROLLER_CLK_OUT_ENB_V);
	u32 stopped = CLOCK(CLK_RST_CONTROLLER_CLK_CPUG_CMPLX);
	u32 cluster = FLOW_CTLR(FLOW_CTLR_BPMP_CLUSTER_CONTROL);
	return _ccplex_checked_read(rails) && _ccplex_checked_read(clocks) &&
		_ccplex_checked_read(stopped) && _ccplex_checked_read(cluster) &&
		context->cluster_captured && cluster == context->cluster_control &&
		!(rails & CCPLEX_CHECKED_RAILS) &&
		!(clocks & BIT(CLK_V_CPUG)) && (stopped & CCPLEX_CHECKED_CPU0_CLOCK_STOP) &&
		_ccplex_checked_reset_state(1) && _ccplex_checked_pmic_field(context->chip, 0) &&
		(context->chip != GP_HIDREV_MAJOR_T210 ||
			_ccplex_checked_gpio5(EXO_P0_CCPLEX_GPIO5_OUTPUT_LOW));
}

static int _ccplex_checked_preflight(void *opaque, uint32_t entry)
{
	struct ccplex_checked_context *context = opaque;
	if (!entry || (entry & 3) ||
		(context->chip != GP_HIDREV_MAJOR_T210 &&
		 context->chip != GP_HIDREV_MAJOR_T210B01))
		return 0;
	u32 rails = PMC(APBDEV_PMC_PWRGATE_STATUS);
	u32 clocks = CLOCK(CLK_RST_CONTROLLER_CLK_OUT_ENB_V);
	u32 csr = SB(SB_CSR);
	u32 cluster = FLOW_CTLR(FLOW_CTLR_BPMP_CLUSTER_CONTROL);
	if (!_ccplex_checked_read(cluster))
		return 0;
	context->cluster_control = cluster;
	context->cluster_captured = 1;
	return _ccplex_checked_read(rails) && _ccplex_checked_read(clocks) &&
		_ccplex_checked_read(csr) && !(rails & CCPLEX_CHECKED_RAILS) &&
		!(clocks & BIT(CLK_V_CPUG)) && !(csr & SB_CSR_NS_RST_VEC_WR_DIS) &&
		_ccplex_checked_reset_state(1) && _ccplex_checked_pmic_field(context->chip, 0) &&
		(context->chip != GP_HIDREV_MAJOR_T210 ||
			_ccplex_checked_gpio5(EXO_P0_CCPLEX_GPIO5_SAFE_DISABLED));
}

static const struct exo_p0_ccplex_ops _ccplex_checked_ops = {
	_ccplex_checked_preflight,
	_ccplex_checked_pmic,
	_ccplex_checked_clocks,
	_ccplex_checked_rail,
	_ccplex_checked_power_readback,
	_ccplex_checked_repair_request,
	_ccplex_checked_repair_wait,
	_ccplex_checked_vector_write,
	_ccplex_checked_vector_readback,
	_ccplex_checked_resets,
	_ccplex_checked_running,
	_ccplex_checked_stopped
};

static enum exo_p0_ccplex_result _ccplex_checked_invalid(
	struct exo_p0_ccplex_report *report)
{
	if (report)
		*report = (struct exo_p0_ccplex_report){
			.phase = EXO_P0_CCPLEX_IDLE,
			.result = EXO_P0_CCPLEX_INVALID,
			.repair_wait = EXO_P0_WAIT_INVALID
		};
	return EXO_P0_CCPLEX_INVALID;
}

enum exo_p0_ccplex_result ccplex_boot_cpu0_checked(
	u32 entry, struct exo_p0_ccplex_report *report)
{
	if (_ccplex_checked_owner != CCPLEX_CHECKED_IDLE || !report)
		return _ccplex_checked_invalid(report);
	_ccplex_checked_context = (struct ccplex_checked_context){ .chip = hw_get_chip_id() };
	enum exo_p0_ccplex_result result = exo_p0_ccplex_start(
		&_ccplex_checked_ops, &_ccplex_checked_context, entry, report);
	if (result == EXO_P0_CCPLEX_OK)
		_ccplex_checked_owner = CCPLEX_CHECKED_RUNNING;
	else if (result == EXO_P0_CCPLEX_UNCERTAIN)
		_ccplex_checked_owner = CCPLEX_CHECKED_QUARANTINED;
	else if (result == EXO_P0_CCPLEX_FAILED)
	{
		_ccplex_checked_owner = CCPLEX_CHECKED_COMPLETE;
		_ccplex_checked_context = (struct ccplex_checked_context){0};
	}
	else
		_ccplex_checked_context = (struct ccplex_checked_context){0};
	return result;
}

enum exo_p0_ccplex_result ccplex_powergate_cpu0_checked(
	struct exo_p0_ccplex_report *report)
{
	if (_ccplex_checked_owner != CCPLEX_CHECKED_RUNNING || !report)
		return _ccplex_checked_invalid(report);
	enum exo_p0_ccplex_result result = exo_p0_ccplex_stop(
		&_ccplex_checked_ops, &_ccplex_checked_context, report);
	_ccplex_checked_owner = result == EXO_P0_CCPLEX_OK ?
		CCPLEX_CHECKED_COMPLETE : CCPLEX_CHECKED_QUARANTINED;
	if (result == EXO_P0_CCPLEX_OK)
		_ccplex_checked_context = (struct ccplex_checked_context){0};
	return result;
}
#endif
