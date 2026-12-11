# R68m1 - bind controller power session to its provider

Baseline Obsidian R14b d0751ee3. User confirms physical controllers
and touch work on the installed UI. This is user acceptance of input,
not qualification of every nested dialog or cold boot.

The power transaction now retains the originating ops identity,
callback tuple and context. A release with a different context,
cloned ops table, modified callback or invalid provider is denied
before any snapshot or apply, without consuming the legitimate
session. Successful restore clears the binding. Caller serialization,
provider/context lifetime and independent recovery of uncertain state
remain required. This is not a hardware ownership lock.

Host and AArch64/QEMU each: 4096 initial states, 32 proof masks,
130 delayed round trips, 41 fault cases, 14 provider substitutions
PASS. Existing 57 UI/MEAPI checks pass. ARM Nyx 538861 bytes,
SHA256 c1f6eb0f06556e26ca91c29b9c5b53b9c791c5520fdd9fd02d3b97d71190a102
identical to installed R14b: inactive transaction removed by linker GC.
Existing unused-function and RWX warnings remain.

Read-only live evidence: Hoag board=3, T210B01 chip=2, flags=185,
clamp_raw=19969, PLLE base=234913026, misc=25088, aux=100671600,
decoded=0. Power on, private resets asserted, both private clocks
off, shared UPHY reset asserted. Not the cold or prepared state.
Mariko PLL values remain raw; no lock/clock readiness inferred.
No register writes, new device update, storage operation, or WLAN
link claim. Next: qualify board-specific existing-state handling
and supply/clamp/PHY evidence before link training.
