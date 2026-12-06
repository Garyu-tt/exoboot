# Nyx dashboard preview R01 (#5, #6)

An additive Exoboot Preview button on classic Home opens a separate dashboard.
Systems calls the existing configured boot-entry view; Images opens existing
emuMMC manager; Hardware and Tools select existing Nyx tabs; Classic Nyx
closes the dashboard. Skrillex and new media/remote functions are explicitly
unavailable in this preview. No automatic boot, config changes or new device
operation is introduced. The original Home and settings remain the default.

Acceptance at this stage: firmware compile and existing host regression gates.
Physical Switch / Switch Lite display layout, touch/Joy-Con navigation, repeated
open/close, original boot flows and hardware menu parity require real-device
tests before release. No claim of full Steam Deck UI or target validation.

Next: split navigation into reusable frontend/service bindings, inventory all
classic actions, implement controller-first focus and per-machine/ISO/disk
views once their services are integrated, then verify parity before changing
the default interface.
