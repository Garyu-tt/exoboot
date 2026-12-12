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
