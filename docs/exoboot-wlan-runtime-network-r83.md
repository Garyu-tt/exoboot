# R83 - end-to-end WPA2 and network backend integration

Parent 59f01b1b. Reuse the original upstream WPA2 state machines,
R82 runtime, existing FullMAC v109 parser, profile selection,
DHCP Ethernet framing and ARP probes in one ARMv4T/QEMU lab.
Replace the direct network-session transition in the test fixture
with the actual normalized backend. Complete a synthetic DHCP
DORA and three conflict probes only after the authenticated
four-message exchange and matching keys. Reject stale DHCP
ticket and premature address commit. No guest forwarding proof
is supplied in the WPA fixture; its management lease is isolated.
Wrong PMK and damaged EAPOL must send no management packets.
Loss clears the lease and retirement precedes scope release.

Add an optional runtime liveness binding to the existing backend,
identified by uplink and runtime tickets. The caller must retain
the runtime until backend retirement and serialize all calls.
Read-only bounded callback cannot reenter. Failure quarantines
the backend, clears lease/cache/DHCP/probe, lowers guest link
and prevents further sends. Clean retirement clears the binding.
This is a liveness check, not proof of authentication, installed
keys, protected data transport or DMA retirement. Firmware
offload remains an independent trusted backend path. No hardware
provider or actual transport activation is added.

ARMv4T (QEMU ARM926): 16 independent scopes x 5 PASS, including
40 successful handshake/DHCP/ARP flows and 40 failed handshakes.
Three public crypto vector checks PASS. Backend 114 cases each
native x86-64, AArch64/QEMU, ASan/UBSan, including synthetic
runtime loss at ASSOCIATING, ADDRESSING and ONLINE. MEAPI 234
passed, six skipped. The host upstream build recipe now links
the existing FullMAC parser; remote CI not verified.
No production Nyx caller, hardware entropy, hardware key install
or real traffic. No firmware changes or device contact.
