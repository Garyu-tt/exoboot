# ACTMON calibration acceptance (R23)

Raw ACTMON observations are not CPU utilization, GPU utilization or RAM bandwidth.
The current experimental firmware uses weight 5 and a 20 ms programmed period;
the 40–60 ms lease is not itself the counter integration period. No default
conversion is qualified. Calibration is offline only.

## Evidence acquisition

Use a recoverable diagnostic boot, one board at a time. Record exact firmware
commit, chip revision, fixed clock configuration (including BPMP, CPU and EMC),
counter source and capture configuration. Exclude stale/failed samples and
samples spanning frequency changes, suspend, or an interrupted acquisition.
Capture the reference during the same hardware observation window. The existing
five-second status/CSV stream alone does not establish window alignment.

* CPU: independent per-core busy/idle reference, with known active core mask;
  distinguish Cortex-A57 from BPMP. A firmware spin loop on BPMP is not an
  A57 workload. Record what the hardware event actually measures.
* BPMP: instrumented scheduled busy and idle intervals with independent timing.
* MC: independently validated memory traffic reference, including the direction
  and definition of the counted bytes; a software memcpy benchmark is not an
  independent measurement of total DRAM traffic. Keep EMC frequency fixed.
* Maxwell: separate GPU engine counter research. Neither MC nor VIC counts
  establish GPU utilization. No calibration mapping provided.

Collect at least two independent training runs and two independent validation
runs for each exact configuration. Include idle, intermediate and high activity.
Preserve raw evidence and acquisition metadata. Never treat Linux counter
weights as interchangeable with the current firmware configuration.

## Offline fit

```sh
python tools/exoboot/actmon_calibrate.py labeled.csv > candidate.json
python tools/check_actmon_calibration.py
```

CSV columns:
```csv
board,firmware,source,clock_khz,period_ms,weight,metric,configuration,split,run_id,raw,reference
```

Use T210/T210B01, source cpu/bpmp/mc, metric busy_percent/bytes_per_second
(the latter only for mc), and split train/validation. The configuration string
must identify the full clock tuple, board/capture method and event selection.
A run_id must uniquely identify the acquisition, never just an arbitrary row.
The script does not verify these claims against hardware.

The fit rejects insufficient coverage, mixed acquisition runs, nonpositive
slope, validation extrapolation and excessive error. Acceptance thresholds
are initial engineering choices: 5 percentage points for busy percent or
5% of the training reference span for throughput. These are not claims
about hardware accuracy. Candidate reports explicitly remain unqualified
even when all synthetic tests pass. No firmware or browser imports them.

## References

Linux Tegra devfreq implementation:
https://github.com/torvalds/linux/blob/master/drivers/devfreq/tegra30-devfreq.c
Tegra210 device tree:
https://github.com/torvalds/linux/blob/master/arch/arm64/boot/dts/nvidia/tegra210.dtsi

The driver uses SoC-specific counter weights for memory activity. Its
frequency-management counters are not proof of the semantics of the
CPU/BPMP counters used in this diagnostic.
