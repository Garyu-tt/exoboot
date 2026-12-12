# R74 - upstream FullMAC event envelope adapter

Parent 50a85f46. Adapt the event layout from the pinned Windows
BCM4356 chip-layer SwWifiEvent and Linux v6.12 brcmfmac fweh.h.
Decode immutable event buffers, validate EtherType, vendor subtype,
OUI, message version, declared payload length and bounded padding.
Vendor header length convention remains unqualified and is not
used for bounds; this is a restricted reference decoder.

Integrate scan events with existing multi-BSS accumulator and
backend lifecycle. Require independently supplied scan identity,
epoch and interface indices. Terminal events without a sync
header require trusted transport binding. Reject mismatching
nonempty terminal headers. Matching link loss or failed join
can retire the current session; link-up alone cannot establish
authentication or start DHCP. Exact peer matching is conservative
and may reject real link-loss events with absent peer fields.
No arbitrary LAN ingress, hardware event source, bus commands,
firmware loading, activation or credential acquisition.

111 backend cases each native x86-64, AArch64/QEMU and ASan/UBSan;
56 synthetic outgoing frames per run. Regression native ESCAN
4364, RSN 65569, D11AC 65536 plus parser checks, network 787,
visual 27, routes 34, MEAPI 240 (234 passed, six skipped).
Existing CI covers updated backend fixture. No Nyx rebuild:
no production caller. No physical target contact. Physical
transport provenance and real firmware ABI remain unqualified.
