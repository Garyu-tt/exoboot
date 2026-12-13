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
provider call. As before, a completed experimental disarm quarantines the
lease because the legacy callback has no stop acknowledgement.

Proof bits are caller assertions, not physical evidence. This change does not
qualify WDT4/TMR9 ownership, PMC reset routing, storage/DMA safety, PicoFly
recovery or an autonomous reset. It adds no command or caller and performs no
MMIO. The ordinary build retains the existing no-argument hook that always
returns false; the receipt type and arm admission code are compiled only with
the experimental define.

Required before physical activation remains: an acknowledged arm/stop
provider, stable register/readback identity, verified reset destination and
recovery, measured timeout, both USB-controller paths, and bounded A/B retry
behavior. The watchdog is not a prerequisite for Skrillex trial activation.
