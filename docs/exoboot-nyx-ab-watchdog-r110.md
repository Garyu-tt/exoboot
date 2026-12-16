# R110 - boot trial watchdog contract

Add optional one-shot watchdog guard with injected timer operations,
bound provider/context and exact A/B trial receipt. Require independent
timer ownership, recovery, storage and DMA qualification. Lab timeout
parameter 20000 ms; not a measured Tegra timeout. No refresh or automatic
rearm. Unknown arm/stop outcomes are terminal. Acknowledged stop must
precede confirmation storage writes; separate compare-and-commit needed.

The actual Nyx confirmation path now checks the running-slot marker
against the trial handoff before attempting confirmation. Existing journal
format and IPL behavior unchanged.

Shared selector tests: 64 proof masks across both directions, mismatched
receipt/slot/provider, health rejection, one-shot stop, uncertain timer
acknowledgements and two simulated watchdog expiries followed by rollback.
Selector and journal fault regressions PASS.
Native Nyx build PASS, 599749 bytes, SHA256
2a72eaf467b92bbe6e1dae309b646e6f0e2dc6b00aa9635ef60aa1912bfd3a5c.
Existing RWX linker and compiler warnings remain.

No physical timer provider is connected to this guard yet. Storage/DMA
safety throughout Nyx startup, timer ownership and reset destination
must be verified before hardware use. Simulated expiry is not evidence
of physical watchdog recovery. No firmware deployment, no retry of the
previous blocked deployment, no PMIC writes. Safe and hosted CI unverified.

## Optional desktop policy for issue #267

The laboratory API above retains 20 seconds and the ordinary selector retains
two attempts. The new `ab_wd_select_once` path takes a monotonic millisecond
clock and requests 60000 ms from an independent timer. Its SD implementation
uses `ab_commit_once`. The ordinary `ab_commit` rejects the special transition.
Neither the desktop feature nor this policy is activated by the stock build.

* An absent timer, clock or qualification selects only the confirmed image.
  An uncertain or already owned timer precludes a new selection.
* Both images are checked before the trial. The fresh activation record has
  two tries. The sole attempt writes zero tries directly, synchronizes the
  inactive journal file and reads it back. Only an exact success acknowledges
  the attempt. A partially consumed legacy trial cannot start a new deadline.
* The timer must be armed before handing control to the candidate. After
  an unconfirmed reset the existing IPL selector sees zero tries and loads
  the prior confirmed image. A reset before the attempt became durable
  could leave a fresh unstarted trial. The old image remains intact.
* Explicit health, the running marker and the original receipt are required.
  A late confirmation is rejected even across a 32-bit clock wrap. The
  provider must also reject expiry racing the stop, and must acknowledge
  actual disarm. Unknown timer outcomes quarantine the lease. Confirmation
  requires a separate journal comparison and durable commit after disarm.

Tests in `tests/exoboot_nyx_ab_select.c` and `tests/exoboot_nyx_ab_sd.c`
exercise both directions, 59999/60000/60001 ms, reset without readiness,
timer errors, 19 FAT failure points per direction and confirmation replay.
They model a subsequent IPL entry. No test induces a hardware reset.

Production integration still needs a qualified provider independent of the
candidate, observed delivery to the correct IPL after an early hang, safe
storage and DMA throughout the armed interval, and a trusted handoff of
the guard between runtimes. Raw function pointers in the guard are local
to the owning runtime. They cannot be serialized into the Nyx mailbox.
Keep installation disabled until physical evidence covers these conditions.
