# R68d3 - integrated native WLAN capture acceptance

Compose R68a-d2 modules in one offline C entry point. Given immutable
synthetic capture inputs and a trusted hash function, check current epoch
and sequence, complete fresh platform evidence, PCI snapshot (bus
mastering disabled), pinned FWM1 manifest, exact board/chip/PCI identity,
bundle digests and NVRAM structure, then BSS results into WLS1 cache.
The PCI identity is decoded from the capture instead of trusting the
caller's identity struct. Each failure returns a stage code and leaves
the previous cache intact. Caller must serialize all access and supply
independent trusted platform/board/manifest evidence. Do not interpret
the return value as permission to activate hardware or proof of a
physical link. A failed capture does not erase historical scan data;
normal cache age and platform lifecycle still govern consumers.
Test uses actual OpenSSL SHA-256, synthetic records and all prior layers.
Checks stale epoch/sequence, missing each evidence bit, timeout,
identity mismatch, tampered manifest/bundle, malformed BSS and empty scan.
No PCIe accesses, transport rings, firmware loading, radio operations,
sockets, management listener, physical console, or deployment.
No production caller; ARM object build only. Actual hardware qualification,
board-specific host controller and FullMAC transport remain blockers.
