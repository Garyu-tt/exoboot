# Bounded CCPLEX CPU0 ownership

`EXO_CCPLEX_CHECKED_POWER=1` compiles a lab-only CPU0 owner for bounded
Skrillex workloads.  No production or default caller uses it.  With no caller,
the linker garbage-collects the adapter and the default and flagged `nyx.bin`
remain byte-identical.

The public entry points are:

```c
enum exo_p0_ccplex_result ccplex_boot_cpu0_checked(
    u32 entry, struct exo_p0_ccplex_report *report);
enum exo_p0_ccplex_result ccplex_powergate_cpu0_checked(
    struct exo_p0_ccplex_report *report);
```

The checked path never locks `SB_CSR.NS_RST_VEC_WR_DIS`.  A caller must already
own I2C5, the CPU regulator, CAR, PMC and CCPLEX exclusively.  It must also have
quiesced USB, SD and every DMA owner required by its workload.  These APIs do
not establish that wider ownership contract.

## Start contract

Start refuses before mutation unless the CPU partitions and CPUG clock are
off, the CPU0 and non-CPU resets are asserted, the reset vector is writable,
the CPU PMIC enable field is off and its board-specific GPIO state is safe.
On Erista, GPIO5 must be in standard-GPIO mode and may be either the normal
`hw_init` disabled input/open-drain state (`0x02`) or the checked-stop
output-low state (`0x00`).  Power-on writes output-high/push-pull config
`0x09`, then waits for exact `0x0d`: bit 2 is the live physical input and
must also report high.  That settle check is bounded by 2,000 microseconds
and 32 reads.  Checked stop requires exact `0x00`, including physical low.
The bit identity follows upstream Linux's NVIDIA-authored
`include/linux/mfd/max77620.h`; its `drivers/gpio/gpio-max77620.c` consumes
bit 2 as `INPUT_VAL`.  Requiring that live bit even for output-high is
deliberately stricter than Linux's ordinary GPIO output-latch query.
The active-cluster register is captured for later restoration.  Because
`EXO_P0_CCPLEX_REFUSED` proves that no mutating callback ran, a caller may fix
the admission condition and retry.  `FAILED`, successful start followed by
successful stop, and `UNCERTAIN` are terminal for the current Nyx boot.

After admission, the owner performs and checks each stage in order:

1. on Erista, drive GPIO5 high and wait for physical-high readback before
   programming MAX77621 defaults; then on both boards write/read back CPU
   voltage and finally enable/read back the regulator;
2. enable PLLX, MSELECT and CPUG and verify PLL lock, source and clock state;
3. enable CRAIL, C0NC and CE0, checking every PMC request and partition bit;
4. require readable RAM-repair state, issue the exact request even if the
   level DONE bit is already asserted, require readable post-write state, then
   wait with both a 10,000 microsecond deadline and a 100,000-read cap;
5. program and read back the legacy and AArch64 reset vectors;
6. verify resets are still asserted, release MSELECT/non-CPU/CPU0 resets, then
   read back rails, clocks, reset state and the vector.

The generic sequence in `exoboot/core/p0_ccplex_checked.h` contains no MMIO and
is host tested.  It never calls the reset-release callback after an earlier
failure.

## Stop and uncertainty

After the first start mutation, every start failure makes exactly one complete
stop attempt.  Stop does not short-circuit: it attempts to assert reset, turn
off CE0/C0NC/CRAIL, verify the partitions, stop and disable the CPU clock,
disable and read back the PMIC, restore the captured active-cluster register,
and finally verify the stopped state.

`EXO_P0_CCPLEX_FAILED` means the launch failed but that full cleanup was
verified.  Any unverified cleanup yields `EXO_P0_CCPLEX_UNCERTAIN`; the adapter
then stays quarantined until the next Nyx boot and will not retry a launch or
stop.  A verified failed launch or successful stop is also terminal for the
current Nyx boot.  This single-owner terminal rule prevents a second run;
RAM-repair DONE itself is a hardware level that may remain asserted and is not
treated as a fresh-event token.  `EXO_P0_CCPLEX_OK` from start proves only the
platform transition and readbacks, not guest progress.  `OK` from stop proves
only the checked stopped state.

The report records phase, detailed failure bits, RAM-repair wait result,
mutation count, reset-release attempt and stop attempt.  A higher-level MEAPI
job must persist this report together with its workload-specific mailbox.

## Verification

`tests/exoboot_p0_ccplex_checked.c` accepts readable initial RAM-repair states
with DONE clear or set, proves one exact request write, rejects pre/post
all-ones reads, injects every start, cleanup and standalone stop failure and
every non-ready bounded-wait result.  It checks that cleanup
always reaches all eight observations and that reset release is never attempted
after an earlier launch failure.  CI also compiles the real adapter for ARMv4T
and checks that both public symbols exist.

The ARMv4T CI gate also relocatably links the real adapter with its PMIC helper
using only `EXO_CCPLEX_CHECKED_POWER`, so the feature flag cannot hide an
unresolved checked-path dependency.

The CAR offsets and fields follow NVIDIA's *Tegra X1 Technical Reference
Manual*, DP-07225-001 v1.3p: `RST_CPU_CMPLX_SET`/`CLR` in sections
5.2.113-5.2.114, the readable `CLK_CPUG_CMPLX` state in 5.2.122, the explicit
G-cluster reset strobes in 5.2.150-5.2.151, and the G-cluster clock-stop
strobes in 5.2.154-5.2.155.  CPU0 clock stop is bit 8.  These offsets and bit
positions are also cross-checked against upstream U-Boot's NVIDIA-authored
`arch/arm/include/asm/arch-tegra/clk_rst.h` register layout.

The first physical trial on 2026-12-13 verified PMIC, clocks, all three rails
and safe cleanup, then stopped at `FAIL_REPAIR_REQUEST` without reset release.
The old adapter could return that failure for a pre-existing DONE level or an
isolated all-ones read; surrounding hardware readbacks and clean stop make the
DONE rejection the dominant diagnosis, but the old report did not retain the
raw register samples.  The CPU did not execute, confirmed slot B remained
intact, and a controlled reload returned to B.  The corrected policy preserves
both all-ones read faults and is awaiting its next physical trial.  The path
does not write NAND or eFuse, and it is not an autonomous watchdog.
