# Checked WDT4/TMR9 programming provider

This lab-only layer replaces the experimental MEAPI watchdog's unchecked
`watchdog_start()` / `watchdog_end()` callbacks with one fixed WDT4/TMR9
transaction and immutable diagnostic receipts.  It remains behind
`EXO_MEAPI_WDT_EXPERIMENTAL=1`; the default firmware has no arm caller and is
byte-identical to the base build.

## Exact contract

The provider accepts a nonzero TMR9 tick value no larger than `0x1fffffff`.
It never accepts a reset mode, timer source, register address or retry bound
from a caller.  Arm always programs:

- TMR9 PTV: `0xc0000000 | ticks` (enable and periodic bits);
- WDT4 CONFIG: `0x00008019` (TMR9, period 1, PMC reset route);
- WDT4 UNLOCK: `0xc45a`;
- WDT4 COMMAND: `START`.

Each observation is exactly four reads: PTV, CONFIG, PTV, CONFIG.  Both pairs
must be equal and neither value may be `UINT32_MAX`.  Arm observes once before
the first write and once after `START`; there is no unbounded retry loop.

PTV equal to zero is the observable idle predicate.  The legacy stop path does
not clear CONFIG, so arm admits only three exact dormant identities:

- `PTV=0, CONFIG=0` after a neutral initialization;
- `PTV=0, CONFIG=0x2019` left by the existing BPMP FIQ watchdog route;
- `PTV=0, CONFIG=0x8019` left by the existing PMC-reset route.

Any other initial identity is a mutation-free refusal.

Stop requires the exact armed PTV and CONFIG identity, then performs the
existing hardware sequence: clear PTV, unlock, `START`, `DISABLE`, and clear
the TMR9 interrupt.  It does not add an unqualified CONFIG write.  The final
four reads must show `PTV=0, CONFIG=0x8019`.

Every attempted write and every completed/failed read is counted in the
receipt.  An invalid argument or arm preflight refusal performs no writes.
Once any write is attempted, a callback failure, read fault, unstable sample
or identity mismatch returns `UNCERTAIN`.

## MEAPI guard integration

The existing generation, provider identity and cooperative `wd_lease` receipt
remain mandatory.  The guarded poll starts only when the checked arm receipt
is `OK`.  Any refused or uncertain arm quarantines the acquired lease and the
USB poll is not entered.  A failed checked stop leaves the guard armed and
quarantines the lease.

Even an `OK` stop receipt still quarantines the lease until cold
initialization.  WDT4 COMMAND/counter state is not readable through this
adapter, so PTV/CONFIG readback is not an acknowledgement that the counter
stopped.  The receipt also does not establish timer exclusivity outside the
cooperative runtime, actual timeout duration, PMC reset delivery, PicoFly
recovery, storage/DMA safety or bounded A/B recovery.

There is still no UI, USB, network or boot caller capable of creating the
qualification receipt.  No watchdog was armed on hardware by this change, and
it is not a prerequisite for Skrillex profile14 testing.

## Verification

Host tests inject every initial observation failure, every arm and stop write
failure, every final observation failure, ignored writes, wrong identities,
provider changes, lease races and ambiguous completion.  GCC and Clang run the
tests with ASan+UBSan.  The ARMv4T job compiles the thin MMIO adapter and the
experimental USB integration without executing either.

Local devkitARM 16.1 results on the merge base:

- default Nyx: 605149 bytes, SHA-256
  `7a2d5fa91e9fa536943401a3cd9bc94d6ca89806684c9e97e3759372cffba950`;
- experimental Nyx: 607037 bytes, SHA-256
  `c4746256c1fdd44fc3bbeb38548534c83834be29be4192c279810a64b857abdc`;
- exported experimental symbols: `watchdog_start_checked` and
  `watchdog_end_checked`.

These build results prove compile isolation and deterministic integration, not
physical watchdog recovery.
