# R24 - passive management and localization backlog

## Management requirements (operator requested)
- [ ] Attach without opening any menu, no exclusive UI session.
- [ ] Keep local input active; remote input is discrete, arbitrated and released
  immediately after the action or on disconnect. Never hold input indefinitely.
- [ ] Separate read-only discovery/health from authenticated control. Pair once
  with a trusted host; visible connection state and local recovery.
- [ ] Move transport to independent scheduler; begin/poll enumeration is the
  first prerequisite. Measure worst-case EP0 and DMA latency; separate RX/TX
  completion, handle disconnect/reset without duplicate requests.
- [ ] Audit BPMP and A57 resource ownership using EXODUS/Tumor. Existing
  FreeBSD ARM64 QEMU tests are not a BPMP ARM7 port. Do not reserve a core
  or replace BPMP firmware until guest-specific handoff and safety checks.
- [ ] For controlled guests, reserve execution, memory and USB resources.
  For stock HOS/L4T, retain native handoff until coexistence is proven.
- [ ] Keep existing local-consent diagnostic mode as fallback.
- [ ] Hardware acceptance: navigation and local touch remain responsive
  during connection, idle, commands and disconnect. Guest hang and reboot
  tested separately. No claim of BMC independence until verified.

## Localization (operator requested)
- [ ] Stable string IDs, English fallback; avoid embedding localized text in
  callbacks, protocol opcodes, filenames or configuration keys.
- [ ] Russian (ru) first translation, English (en) retained.
- [ ] Extend existing InterUI font chain for Cyrillic (including Yo/yo);
  existing font tables cover ASCII 32..126 only. Verify UTF-8 decoder,
  symbol font fallback, licensing and binary footprint.
- [ ] Language selector in Interface Settings; persist language, recover
  to English if missing or invalid.
- [ ] Translate navigation, setup, diagnostics, nested native tools,
  destructive-operation warnings and progress/results. Preserve log codes.
- [ ] Geometry tests for long Russian labels, physical screen check,
  missing-key fallback tests, verify no untranslated safety warnings.

R24 widens the double-chevron and splits controller enumeration into
begin/poll operations for EDCI and XDCI, with legacy blocking wrappers
retained. This is not yet an automatically started background service.

## MEAPI browser interface (operator requested, R50 backlog)
- [x] R52: loopback read-only HTTP status, capability and PNG snapshot API;
  mirrors the desktop session without claiming USB again.
- [ ] Headless shared gateway, browser control leases and session management.
- [x] R53: responsive read-only HTML observer, screen and session telemetry.
- [x] R54: password-free local USB observer; automatic browser connection.
  Network access remains separate, with explicit authentication policy.
- [ ] Browser pointer, keyboard/virtual Joy-Con, power controls and update status.
- [x] R55: optional loopback WebSocket frame/status delivery; latest-frame slot,
  credit-based backpressure and HTTP fallback.
- [x] R56: browser pointer and keyboard Joy-Con, single controller lease,
  bounded input and disconnect/epoch cleanup; synthetic acceptance.
- [x] R57: standalone local MEAPI gateway without desktop UI; synthetic acceptance.
- [x] R58: browser power controls, confirmation, single request and separate ACK status; synthetic acceptance.
- [x] R59: opt-in Windows user Startup helper, non-mutating preview and terminal exit diagnostics.
- [ ] Qualify actual Windows logon startup and USB hotplug on hardware.
- [ ] Default loopback binding, explicit opt-in LAN/VPN access, TLS when remote,
  authenticated sessions, origin/CSRF checks and per-action authorization.
  Keep USB authentication material server-side; never expose raw USB or
  arbitrary memory/command endpoints to browsers.
- [ ] Explicit power confirmation, no automatic replay; show ACK versus
  observed completion separately. Test browser compatibility, contention,
  disconnect/reconnect, and permissions against mock devices before hardware.
- [ ] Native first; Safe gets qualified shared changes later.

## MEAPI Network Fabric (operator direction)
- [x] R60: pure reference contract for physical ownership, virtual NICs, IPv4 profiles and forwarding-mode selection.
- [x] R61: scoped USB poll diagnostics and compile-qualified one-shot watchdog candidate (default disarmed).
- [ ] Hardware watchdog activation, physical recovery and storage/DMA qualification.
- [x] R62: resident ownership/handoff policy contract; host-model acceptance only.
- [ ] Actual resident supervisor, memory/DMA isolation and qualified guest handoff.
- [x] R63: Linux NetworkManager WLAN adapter (scan/status), mocked acceptance.
- [ ] Physical Linux radio qualification, profile control and bare-metal PCIe WLAN port.
- [ ] Preboot WLAN backend and measured ownership/handoff; reuse compatible existing drivers.
- [x] R64a: bounded virtual Ethernet switch reference model and priority queue tests.
- [x] R64b: IPv4 address lease coordination and independent static profiles; reference-model tests.
- [x] R64c: offline proxy-ARP ownership decisions; no live ARP responder.
- [x] R64d: offline IPv4 routing/NAPT tuple model with bounded flow table.
- [x] R64e: integrated synthetic bridge/routed transport and bounded local diagnostic scheduling.
- [ ] Real packet transport and measured QoS; authenticated management boundary.
- [ ] Live network-stack integration, checksums, protocol state and port quarantine.
- [ ] DHCP protocol adapter and upstream lease negotiation.
- [ ] Packet routing/bridge/NAT, DHCP/ARP and network conflict validation.
- [x] R65: shared non-secret WLAN profile snapshot, per-role IPv4 settings, atomic file persistence and opaque credential references.
- [ ] Protected credential provider, live profile sync and WLAN control plane.
- [x] R66: virtual WLAN reference control plane, shared scan/profile views and inert association intents.
- [x] R67a: offline read-only management authorization/lifecycle contract and synthetic acceptance.
- [x] R67b: in-memory mutual TLS 1.3 read-only lab; no listener or live management transport.
- [x] R68a: native bounded WLAN scan ABI/cache and Nyx unavailable status; host and ARM build qualification.
- [x] R68b: native PCIe configuration snapshot validation; U-Boot/Linux port dependency inventory.
- [x] R68c: native platform qualification lifecycle, bounded evidence and release tests; no hardware actions.
- [x] R68d1: offline FullMAC v109 BSS result decoder and atomic WLS1 adapter; ARM compile qualification.
- [x] R68d2a: native offline packed NVRAM structural validation; no board-data changes.
- [x] R68d2b1: offline exact board/chip/PCI identity and digest-pinned bundle validation.
- [x] R68d2b2: pinned FWM1 manifest decoder and actual host libcrypto SHA-256 qualification.
- [x] R68d3: integrated native offline WLAN capture pipeline; actual host SHA-256 and atomic cache acceptance.
- [ ] Trusted manifest pin provisioning, native SE ownership/hash qualification and FullMAC PCIe transport.
- [ ] Qualified board-specific power/clock/UPHY implementation and physical observations.
- [x] R68e1: native Tegra downstream PCIe configuration aperture mapping and captured-page reads.
- [ ] Board-qualified PCIe host/PHY backend and read-only hardware acceptance.
- [ ] Independently authenticated and isolated management transport; physical WLAN qualification.
- [ ] Cooperative guest virtual WLAN and resident IPMI; qualify Horizon, Linux and Windows separately.
