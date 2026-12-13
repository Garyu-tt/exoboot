# Experimental watchdog qualification receipt

The lab-only `EXO_MEAPI_WDT_EXPERIMENTAL` USB watchdog no longer accepts a
free boolean qualification. An independent lab qualifier must supply one
immutable receipt for one enumeration or bulk poll. The receipt binds a fresh
monotonic generation, the exact callback provider, the cooperative watchdog
lease object and its next token, and the complete timer-exclusivity, recovery,
storage-safety and DMA-safety proof mask.

The request is accepted only while the lease is idle and unquarantined. The
next guarded poll consumes it before acquiring ownership or calling a provider.
A different scope/provider/lease, replay, ownership race, epoch exhaustion or
uncertain state cannot arm. A raced acquisition is released before any
provider call. The experimental provider now requires exact, stable
PTV/CONFIG receipts for arm and stop. A completed disarm still quarantines the
lease because WDT4 COMMAND/counter state is not readable and therefore is not
acknowledged.

Proof bits are caller assertions, not physical evidence. The checked provider
does not qualify WDT4/TMR9 ownership outside the cooperative lease, PMC reset
delivery, storage/DMA safety, PicoFly recovery or an autonomous reset. It adds
no command or caller; the MMIO adapter is linked only with the experimental
define and was not activated on hardware. The ordinary build retains the
existing no-argument hook that always returns false.

Required before physical activation remains: observable COMMAND/counter stop
acknowledgement or a separately safe cold-reset policy, verified reset
destination and recovery, measured timeout, both USB-controller paths, and
bounded A/B retry behavior. The watchdog is not a prerequisite for Skrillex
trial activation. See `exoboot-wdt4-checked-provider.md` for the exact bounded
register transaction and its limits.
